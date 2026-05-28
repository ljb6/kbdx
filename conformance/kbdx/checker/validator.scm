;; Trace validator v1. Ghost state tracks physical presses, observable intents,
;; outputs, and layers to enforce cross-event invariants.
;;
;; Environment violations -> (ASSUME #f)
;; Firmware violations     -> (ASSERT #f ...)

;; Checker state is local per validator instance; avoid global shared locations.
;; Public entrypoints:
;; - make-validator-state / current-validator-state: create/use a state record
;; - validator-init!: convenience to install a fresh state in the parameter
;; - check-frame!: validate one frame (signature: (st frame) or just frame
;;   if current-validator-state is set)
;; - check-final!: verify balanced state at end (st optional)
;; - emit!: emits through check-frame! if state bound, then traces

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

(define (process-edge! event st)
  (let ((op (car event))
        (pk (cadr event)))
    (cond
      ((eq? op 'press)
       (let ((pressed (state-pressed st)))
         (when (hash-table-exists? pressed pk)
           (env-violation!))
         (hash-table-set! pressed pk 0)))
      ((eq? op 'release)
       (let* ((pressed (state-pressed st))
              (present? (hash-table-exists? pressed pk)))
         (when (not present?) (env-violation!))
         (let ((latch-count (hash-table-ref/default pressed pk 0)))
           (when (<= latch-count 0)
             (fw-violation! "missing latch in press interval"))
           (hash-table-delete! pressed pk))))
      (else
       (fw-violation! "unsupported input event")))))

(define (process-output-event! event st)
  (case (car event)
    ((down)
     (state-inc! (state-outs st) (cadr event)))
    ((up)
     (state-dec! (state-outs st) (cadr event) "output up without down"))
    ((latch)
     (let* ((pk (cadr event))
            (pressed (state-pressed st))
            (present? (hash-table-exists? pressed pk)))
       (when (not present?) (fw-violation! "latch without press"))
       (state-inc! pressed pk)))
    ((add)
     (state-inc! (state-layers st) (cadr event)))
    ((rem)
     (state-dec! (state-layers st) (cadr event) "layer rem without add"))
    (else
     (fw-violation! "unsupported output event"))))

(define (check-frame! st-or-frame frame-or-void)
  (let* ((st (if (eq? frame-or-void #f) (current-validator-state) st-or-frame))
         (frame (if (eq? frame-or-void #f) st-or-frame frame-or-void)))
    (cond
      ((not st) (error "validator state not initialized"))
      ((not (frame? frame))
       (if (and (tagged-list? frame) (eq? (frame-kind frame) 'in))
           (env-violation!)
           (fw-violation! "malformed non-input frame")))
      ((input-frame? frame)
       (for-each (lambda (event) (process-edge! event st))
                 (frame-events frame)))
      ((output-frame? frame)
       (for-each (lambda (event) (process-output-event! event st))
                 (frame-events frame)))
      (else
       (fw-violation! "unsupported frame kind")))))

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

(define (emit! frame)
  (let ((st (current-validator-state)))
    (when st (check-frame! st frame)))
  (trace-push! frame)
  frame)

(define (input->synthetic-latch-frame frame)
  (if (input-frame? frame)
      (let ((latches
             (fold-right
              (lambda (event acc)
                (if (and (pair? event) (eq? (car event) 'press))
                    (cons (make-event 'latch (cadr event) 'L_SYN) acc)
                    acc))
              '()
              (frame-events frame))))
        (and (pair? latches) (make-frame 'out (frame-ts frame) latches)))
      #f))

(define (make-stream-validator-task done-ch in-ch out-ch synth-frame older-output?)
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
                (check-frame! st out-frame)
                (loop c-in
                      (if (number? nc-out) nc-out c-out)
                      in-open
                      (and out-open (not (eq? out-frame 'CLOSED)))))
               (else
                (ASSERT (and in-ready? out-ready?)
                        "validator streams must advance in lockstep")
                (when in-ready?
                  (check-frame! st in-frame)
                  (when synth-frame
                    (let ((synth (synth-frame in-frame)))
                      (when synth (check-frame! st synth)))))
                (when out-ready?
                  (check-frame! st out-frame))
	                (loop (if (number? nc-in) nc-in c-in)
	                      (if (number? nc-out) nc-out c-out)
	                      (and in-open (not (eq? in-frame 'CLOSED)))
	                      (and out-open (not (eq? out-frame 'CLOSED)))))))))))))
