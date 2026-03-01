;; Baseline binding language + ideal model firmware (v0).
;;
;; This model is intentionally side-effectful: it keeps its own internal
;; mutable state and exposes a reset!/step! interface suitable for replay-based
;; model checking.

(define bind-trns 'trns)
(define bind-noop 'noop)

(define *model-keymap* '())
(define *model-active-layers* '(0)) ; list of active layers (top-first)
(define *model-latch* '())          ; alist pk -> (bind-id . binding)
(define *model-bind-counter* 0)     ; integer

(define (bind-kc kc)
  (list 'kc kc))

(define (bind-mo L)
  (list 'mo L))

(define (binding-kc? b)
  (and (pair? b) (eq? (car b) 'kc) (pair? (cdr b)) (null? (cddr b))))

(define (binding-mo? b)
  (and (pair? b) (eq? (car b) 'mo) (pair? (cdr b)) (null? (cddr b))))

(define (binding-kc b) (cadr b))
(define (binding-layer b) (cadr b))

;; Reset the model to the initial state for a fresh execution.
;;
;; The harness calls this at the start of every (tmc) execution replay.
(define (model-reset! km)
  (set! *model-keymap* km)
  (set! *model-active-layers* '(0))
  (set! *model-latch* '())
  (set! *model-bind-counter* 0)
  #t)

;; Allocate a fresh opaque bind id symbol for a press interval.
(define (fresh-bind-id!)
  (let ((n *model-bind-counter*))
    (set! *model-bind-counter* (+ *model-bind-counter* 1))
    (string->symbol (string-append "B" (number->string n)))))

(define (remove-first x lst)
  (let loop ((rest lst) (acc '()) (removed? #f))
    (cond
      ((null? rest) (reverse acc))
      ((and (not removed?) (equal? (car rest) x))
       (loop (cdr rest) acc #t))
      (else (loop (cdr rest) (cons (car rest) acc) removed?)))))

(define (resolve-binding pk)
  (let loop ((ls *model-active-layers*))
    (cond
      ((null? ls) bind-noop)
      (else
        (let* ((L (car ls))
               (b (keymap-ref *model-keymap* L pk bind-trns)))
          (if (eq? b bind-trns)
              (loop (cdr ls))
              b))))))

(define (latch! pk bind-id binding)
  (set! *model-latch*
        (cons (cons pk (cons bind-id binding))
              (alist-delete pk *model-latch* equal?)))
  #t)

(define (unlatch! pk)
  (set! *model-latch* (alist-delete pk *model-latch* equal?))
  #t)

(define (lookup-latched pk)
  (let ((p (assoc pk *model-latch*)))
    (and p (cdr p))))

;; Apply the press/release semantics of a resolved binding.
;;
;; `op` must be 'down or 'up. Returns (values status events msg) where
;; status is 'ok | 'fail.
(define (binding-action->events op t binding)
  (cond
    ((eq? binding bind-noop) (values 'ok '() #f))
    ((binding-kc? binding)
     (values 'ok
             (list (if (eq? op 'down)
                       (ev-out-down (binding-kc binding) t)
                       (ev-out-up (binding-kc binding) t)))
             #f))
    ((binding-mo? binding)
     (let* ((L (binding-layer binding))
            (layers *model-active-layers*))
       (if (eq? op 'down)
           (begin
             (set! *model-active-layers* (cons L layers))
             (values 'ok (list (ev-int-layer-on L t)) #f))
           (begin
             (set! *model-active-layers* (remove-first L layers))
             (values 'ok (list (ev-int-layer-off L t)) #f)))))
    (else
      (values 'fail '() "unknown binding"))))

;; Step the model by consuming one input event.
;;
;; Returns a vector: #(status events msg)
;; - status: 'ok | 'assume | 'fail
;; - events: list of emitted (out ...) and (int ...) events (does not include the input)
;; - msg: failure explanation when status is 'fail, otherwise ignored (#f)
(define (model-step1! ev)
  (cond
    ((ev-in? ev)
     ;; process each in-action sequentially
     (letrec ((handle-down
               (lambda (pk t acts acc)
                 (let* ((binding (resolve-binding pk))
                        (bind-id (fresh-bind-id!)))
                   (latch! pk bind-id binding)
                   (let-values (((st evs msg) (binding-action->events 'down t binding)))
                     (cond
                       ((eq? st 'ok)
                        (let ((bind-ev (ev-int-bind pk bind-id t)))
                          (loop-actions (cdr acts) (append (cons bind-ev evs) acc))))
                       ((eq? st 'assume) (vector 'assume '() #f))
                       (else (vector 'fail '() msg)))))))
              (handle-up
               (lambda (pk t acts acc)
                 (let ((latched (lookup-latched pk)))
                   (if (not latched)
                       (vector 'assume '() #f)
                       (let-values (((st evs msg) (binding-action->events 'up t (cdr latched))))
                         (unlatch! pk)
                         (cond
                           ((eq? st 'ok)
                            (loop-actions (cdr acts) (append evs acc)))
                           ((eq? st 'assume) (vector 'assume '() #f))
                           (else (vector 'fail '() msg))))))))
              (loop-actions
               (lambda (acts acc)
                 (if (null? acts)
                     (vector 'ok (reverse acc) #f)
                     (let* ((act (car acts))
                            (op (car act))
                            (pk (cadr act))
                            (t (ev-t ev)))
                       (cond
                         ((eq? op 'down) (handle-down pk t acts acc))
                         ((eq? op 'up) (handle-up pk t acts acc))
                         (else
                          (vector 'fail '() "model-step!: expected down/up action"))))))))
       (loop-actions (ev-actions ev) '())))

    (else (vector 'fail '() "model-step!: expected input event"))))

;; Step the model by consuming a whole tick worth of input events.
;;
;; `tick` may be a list or vector of `(in ...)` events (or a single event for convenience).
;; Returns a vector: #(status events msg) with the concatenated events from processing
;; the tick sequentially.
(define (model-step! tick)
  (define (tick->list x)
    (cond
      ((null? x) '())
      ((pair? x) x)
      ((vector? x) (vector->list x))
      (else (list x))))

  (let loop ((evs (tick->list tick)) (out-rev '()))
    (if (null? evs)
        (vector 'ok (reverse out-rev) #f)
        (let* ((r (model-step1! (car evs)))
               (status (vector-ref r 0))
               (outs (vector-ref r 1))
               (msg (vector-ref r 2)))
          (cond
            ((eq? status 'ok)
             (let* ((acts (apply append (map ev-actions outs)))
                    (grouped (if (null? outs)
                                 '()
                                 (list (apply ev-out (ev-t (car evs)) acts)))))
               (loop (cdr evs) (append (reverse grouped) out-rev))))
            ((eq? status 'assume) (vector 'assume '() #f))
            ((eq? status 'fail) (vector 'fail '() msg))
            (else (vector 'fail '() (list "model-step!: unknown status" status))))))))

;; Initialize the model for harness-driven execution.
(define (model-init! km)
  (model-reset! km))

;; Consume one input event and emit model outputs through the checker hooks.
(define (model-handle-in! ev)
  (let* ((r (model-step! (list ev)))
         (status (vector-ref r 0))
         (evs (vector-ref r 1))
         (msg (vector-ref r 2)))
    (cond
      ((eq? status 'ok)
       (for-each emit! evs)
       #t)
      ((eq? status 'assume)
       (ASSUME #f))
      ((eq? status 'fail)
       (ASSERT #f msg))
      (else
       (ASSERT #f (list "model-handle-in!: unknown status" status))))))
