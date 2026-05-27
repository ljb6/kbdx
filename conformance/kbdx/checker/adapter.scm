;; Conversion helpers at the boundary between physical input, C FFI objects, and
;; the abstract event vocabulary used by the conformance checks.

(define (filter-actions frame . acts)
  (append (list (car frame) (cadr frame))
          (filter (lambda (event)
                    (memq (car event) acts))
                  (cddr frame))))

(define (observable-output frame)
  (filter-actions frame 'down 'up 'action))

(define (send-observable-output ch frame)
  (SEND ch (observable-output frame)))

(define (recv-pair left right count)
  (let ((l (RECV left count))
        (r (RECV right count)))
    (values l r)))

(define (act->kevent-raw act)
  (if (and (pair? act)
           (or (eq? (car act) 'down) (eq? (car act) 'up)))
      (+ (* 2 (cadr act))
         (if (eq? (car act) 'down) 1 0))
      #f))

(define (make-intent->event-action kind press keycode action-name-hash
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

(define (drain-intent-actions pop-intent! intent-rbuf intent intent->event-action)
  (let loop ((acc '()))
    (if (pop-intent! intent-rbuf intent)
        (let ((act (intent->event-action intent)))
          (if act
              (loop (cons act acc))
              (loop acc)))
        (reverse acc))))
