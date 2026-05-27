(define-library (kbdx tmc)
  (export
    *pending-hooks*
    non-preemptible
    START-TASK)

  (import (scheme base)
          (tmc core))

  (begin
    (define (non-preemptible thunk)
      (lambda ()
        (atomic-block (thunk))))

    (define-syntax START-TASK
      (syntax-rules ()
        ((_ task)
         (SPAWN (non-preemptible task)))))))
