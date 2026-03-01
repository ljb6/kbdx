(define-library (kbdx validator)
  (export
    emit!
    input->synthetic-bind-event
    make-stream-validator-task)

  (import (scheme base)
          (scheme cxr)
          (srfi 1)
          (srfi 69)
          (tmc)
          (tmc core)
          (tmc chan)
          (kbdx event)
          (kbdx trace))

  (include "checker/validator.scm"))
