;; Conversion helpers at the boundary between physical input, C FFI objects, and
;; the abstract event vocabulary used by the conformance checks.

(define (input-event->kevent-raw event)
  (if (and (pair? event)
           (or (eq? (car event) 'down) (eq? (car event) 'up)))
      (+ (* 2 (cadr event))
         (if (eq? (car event) 'down) 1 0))
      #f))

(define (make-intent->event kind press keycode action-name-hash
                            action-arg-u16 key-kind action-kind
                            hash->action-name)
  (lambda (intent)
    (let ((k (kind intent)))
      (cond
        ((= k key-kind)
         (let* ((code (keycode intent))
                (kc (keycode->kc-symbol code)))
           (ASSERT kc "not a mapped keycode")
           (if (press intent)
               (make-event 'down kc)
               (make-event 'up kc))))
        ((= k action-kind)
         (let* ((hash (action-name-hash intent))
                (name (hash->action-name hash))
                (arg (action-arg-u16 intent)))
           (ASSERT name "action intent without observable name")
           (if (press intent)
               (make-event 'action 'down name arg)
               (make-event 'action 'up name arg))))
        (else #f)))))

(define (drain-intent-events pop-intent! intent-rbuf intent intent->event)
  (let loop ((acc '()))
    (if (pop-intent! intent-rbuf intent)
        (let ((event (intent->event intent)))
          (if event
              (loop (cons event acc))
              (loop acc)))
        (reverse acc))))
