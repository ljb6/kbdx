(define-library (kbdx tmc)
  (export
    *pending-hooks*
    non-preemptible)

  (import (scheme base)
          (tmc core))

  (begin
    (define (non-preemptible thunk)
      (lambda ()
        (atomic-block (thunk))))))
