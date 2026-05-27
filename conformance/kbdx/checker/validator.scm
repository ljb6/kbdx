;; Trace validator v1 (grouped binding events). Ghost state tracks presses,
;; outputs, and layers to enforce cross-event invariants.
;;
;; Environment violations -> (ASSUME #f)
;; Firmware violations     -> (ASSERT #f ...)

;; Checker state is local per validator instance; avoid global shared locations.
;; Public entrypoints:
;; - make-validator-state / current-validator-state: create/use a state record
;; - validator-init!: convenience to install a fresh state in the parameter
;; - check-event!: validate a single event (signature: (st ev) or just ev
;;   if current-validator-state is set)
;; - check-final!: verify balanced state at end (st optional)
;; - emit!: emits through check-event! if state bound, then traces

;; Hash function tuned for simple key types used here.
(define (state-hash k)
  (cond
    ((integer? k) (modulo (abs k) 4096))
    ((symbol? k) (string-hash (symbol->string k)))
    ((string? k) (string-hash k))
    (else 0)))

(define (find p lst)
  (let loop ((xs lst))
    (cond
      ((null? xs) #f)
      ((p (car xs)) (car xs))
      (else (loop (cdr xs))))))
(define (andmap p lst)
  (let loop ((xs lst))
    (if (null? xs) #t (and (p (car xs)) (loop (cdr xs))))))

(define (make-validator-state)
  (let ((table (lambda () (make-hash-table))))
    (list (cons 'pressed (table))
          (cons 'outs (table))
          (cons 'layers (table)))))

(define current-validator-state (make-parameter #f))

(define (state-pressed st) (cdr (assoc 'pressed st)))
(define (state-outs st) (cdr (assoc 'outs st)))
(define (state-layers st) (cdr (assoc 'layers st)))

(define (validator-init!)
  (let ((st (make-validator-state)))
    (current-validator-state st)
    st))

(define (state-inc! loc k)
  (let ((n (hash-table-ref/default loc k 0)))
    (hash-table-set! loc k (+ n 1))))

(define (state-dec! loc k what)
  (let* ((n (hash-table-ref/default loc k 0)))
    (when (<= n 0) (ASSERT #f what))
    (let ((n2 (- n 1)))
      (if (= n2 0)
          (hash-table-delete! loc k)
          (hash-table-set! loc k n2)))))

(define (env-violation!)
  (ASSUME #f))

(define (fw-violation! msg)
  (error msg))

(define (process-in-action! act st)
  (let ((op (car act))
        (pk (cadr act)))
    (cond
      ((eq? op 'down)
       (let ((pressed (state-pressed st)))
         (when (hash-table-exists? pressed pk)
           (env-violation!))
         (hash-table-set! pressed pk 0)))
      ((eq? op 'up)
       (let* ((pressed (state-pressed st))
              (present? (hash-table-exists? pressed pk)))
         (when (not present?) (env-violation!))
         (let ((bind-count (hash-table-ref/default pressed pk 0)))
           (when (<= bind-count 0)
             (fw-violation! "missing bind in press interval"))
           (hash-table-delete! pressed pk))))
      (else
       (fw-violation! "unsupported input action")))))

(define (process-out-action! act st)
  (case (car act)
    ((down)
     (state-inc! (state-outs st) (cadr act)))
    ((up)
     (state-dec! (state-outs st) (cadr act) "output up without down"))
    ((bind)
     (let* ((pk (cadr act))
            (pressed (state-pressed st))
            (present? (hash-table-exists? pressed pk)))
       (when (not present?) (fw-violation! "bind without press"))
       (state-inc! pressed pk)))
    ((add)
     (state-inc! (state-layers st) (cadr act)))
    ((rem)
     (state-dec! (state-layers st) (cadr act) "layer rem without add"))
    (else
     (fw-violation! "unsupported output action"))))

(define (check-event! st-or-ev ev-or-void)
  (let* ((st (if (eq? ev-or-void #f) (current-validator-state) st-or-ev))
         (ev (if (eq? ev-or-void #f) st-or-ev ev-or-void)))
    (cond
      ((not st) (error "validator state not initialized"))
      ((not (ev-valid? ev))
       (if (and (ev? ev) (eq? (frame-kind ev) 'in))
           (env-violation!)
           (fw-violation! "malformed non-input event")))
      ((ev-in? ev)
       (for-each (lambda (a) (process-in-action! a st)) (frame-events ev)))
      ((ev-out? ev)
       (for-each (lambda (a) (process-out-action! a st)) (frame-events ev)))
      (else
       (fw-violation! "unsupported event kind")))))

(define (check-final! . maybe-st)
  (let ((st (if (null? maybe-st) (current-validator-state) (car maybe-st))))
    (when (not st) (error "validator state not initialized"))
    (let ((pressed (state-pressed st))
          (outs (state-outs st))
          (layers (state-layers st)))
      (when (not (= (hash-table-size pressed) 0))
        (env-violation!))
      (when (not (= (hash-table-size outs) 0))
        (fw-violation! "unbalanced output at end-of-trace"))
      (when (not (= (hash-table-size layers) 0))
        (fw-violation! "unbalanced layers at end-of-trace"))
      #t)))

(define (emit! ev)
  (let ((st (current-validator-state)))
    (when st (check-event! st ev)))
  (trace-push! ev)
  ev)

(define (input->synthetic-bind-event ev)
  (if (and (ev? ev) (ev-in? ev))
      (let ((binds
             (fold-right
              (lambda (act acc)
                (if (and (pair? act) (eq? (car act) 'down))
                    (cons (make-event 'bind (cadr act) 'B_SYN) acc)
                    acc))
              '()
              (frame-events ev))))
        (and (pair? binds) (make-frame 'out (frame-ts ev) binds)))
      #f))

(define (make-stream-validator-task done-ch in-ch out-ch synth-event older-output?)
  (let ((st (make-validator-state)))
    (current-validator-state st)
    (let loop ((c-in 0) (c-out 0) (in-open #t) (out-open #t))
      (let* ((rin (if in-open (RECV in-ch c-in) (cons 'CLOSED c-in)))
             (in-frame (car rin))
             (nc-in (cdr rin))
             (rout (if out-open (RECV out-ch c-out) (cons 'CLOSED c-out)))
             (out-frame (car rout))
             (nc-out (cdr rout)))
        (cond
          ((and (eq? in-frame 'CLOSED) (eq? out-frame 'CLOSED))
           (check-final! st)
           (CLOSE done-ch)
           (STOP))
          ((eq? in-frame 'EMPTY)
           (AWAIT in-ch)
           (loop c-in c-out in-open out-open))
          ((eq? out-frame 'EMPTY)
           (AWAIT out-ch)
           (loop c-in c-out in-open out-open))
          (else
           (let ((in-ready? (and (not (eq? in-frame 'EMPTY))
                                 (not (eq? in-frame 'CLOSED))))
                 (out-ready? (and (not (eq? out-frame 'EMPTY))
                                  (not (eq? out-frame 'CLOSED)))))
             (cond
               ((and older-output?
                     in-ready?
                     out-ready?
                     (< (frame-ts out-frame) (frame-ts in-frame)))
                (check-event! st out-frame)
                (loop c-in
                      (if (number? nc-out) nc-out c-out)
                      in-open
                      (and out-open (not (eq? out-frame 'CLOSED)))))
               (else
                (ASSERT (and in-ready? out-ready?)
                        "validator streams must advance in lockstep")
                (when in-ready?
                  (check-event! st in-frame)
                  (when synth-event
                    (let ((synth (synth-event in-frame)))
                      (when synth (check-event! st synth)))))
                (when out-ready?
                  (check-event! st out-frame))
	                (loop (if (number? nc-in) nc-in c-in)
	                      (if (number? nc-out) nc-out c-out)
	                      (and in-open (not (eq? in-frame 'CLOSED)))
	                      (and out-open (not (eq? out-frame 'CLOSED)))))))))))))
