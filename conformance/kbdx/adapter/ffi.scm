;; Conversion helpers at the boundary between edge events, C FFI objects, and
;; the frame event vocabulary used by the conformance checks.

(define (edge-event->edge-byte event)
  (if (and (pair? event)
           (or (eq? (car event) 'press) (eq? (car event) 'release)))
      (+ (* 2 (cadr event))
         (if (eq? (car event) 'press) 1 0))
      #f))

(define (make-intent->event kind down keycode mods action-name-hash
                            action-arg-u16 key-kind mod-kind action-kind
                            hash->action-name)
  (lambda (intent)
    (let ((k (kind intent)))
      (cond
        ((= k key-kind)
         (let* ((code (keycode intent))
                (kc (keycode->kc-symbol code)))
           (ASSERT kc "not a mapped keycode")
           (if (down intent)
               (make-event 'down kc)
               (make-event 'up kc))))
        ((= k mod-kind)
         (if (down intent) (make-event 'mod-down (mods intent))
             (make-event 'mod-up (mods intent))))
        ((= k action-kind)
         (let* ((hash (action-name-hash intent))
                (name (hash->action-name hash))
                (arg (action-arg-u16 intent)))
           (ASSERT name "action intent without observable name")
           (if (down intent)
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
