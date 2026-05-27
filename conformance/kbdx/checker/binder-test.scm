(import (scheme base)
        (scheme cxr)
        (srfi 64)
        (tmc)
        (tmc report)
        (tmc chan)
        (kbdx tmc))

;; White-box includes to avoid library path issues in tests.
(include "event.scm")

;; Stub validator interface pieces binder depends on.
(define (kb-assert cnd msg) (ASSERT cnd msg))

;; Placeholder emit! overwritten by binder when handling events.
(define (emit! ev)
  (error "emit! should be wrapped by binder" ev))

(include "binder.scm")

(define (stub-core-init)
  (WRITE 'core-init #t))

(define (stub-core-handle-in! ev)
  ;; log handled inputs and emit two output events
  (WRITE 'handled (cons ev (READ 'handled)))
  (emit! (make-frame 'out (frame-ts ev) (list (make-event 'down 'KC_A))))
  (emit! (make-frame 'out (frame-ts ev) (list (make-event 'up 'KC_A)))))

(define (stub-generator in-core)
  (ATOMIC
    (SEND in-core (make-frame 'in 1 (list (make-event 'down 1))))
    (CLOSE in-core)
    (STOP)))

(define (drain-queue ch)
  (let loop ((acc '()))
    (let ((v (RECV ch)))
      (cond
        ((eq? v 'EMPTY) (reverse acc))
        ((eq? v 'CLOSED) (reverse acc))
        (else (loop (cons v acc)))))))

(define (binder-test-run)
  (CHAN 'in-core)
  (CHAN 'out-check)
  (CHAN 'done)

  (SPAWN (lambda () (stub-generator 'in-core)))
  (SPAWN (lambda () (binder-task stub-core-init stub-core-handle-in!
                                 'in-core 'out-check)))

  (POSTCONDITION
    (let ((out (drain-queue 'out-check)))
      (ASSERT (READ 'core-init) "core-init! should run once")
      (ASSERT (equal? (reverse (READ 'handled))
                      (list (make-frame 'in 1 (list (make-event 'down 1)))))
              "core sees the input event")
      (ASSERT (equal? out
                      (list (make-frame 'out 1 (list (make-event 'down 'KC_A)))
                            (make-frame 'out 1 (list (make-event 'up 'KC_A)))))
              "binder forwards emit! via out-check")
      (ASSERT (eq? (RECV 'out-check) 'CLOSED) "out-check is closed")
      #t))

  (parameterize ((*pending-hooks* (list (lambda () #f))))
    (EXPLORE)
    *last-explore-report*))

(test-begin "binder")
(INIT 'core-init #f)
(INIT 'handled '())
(test-equal "binder wraps emit! and closes out channel"
  #t
  (> (report-ref (binder-test-run) 'executions) 0))
(test-end "binder")
