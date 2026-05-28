(define-library (kbdx checker validator)
  (export
    emit!
    input->synthetic-latch-frame
    make-stream-validator-task)

  (import (scheme base)
          (scheme cxr)
          (srfi 1)
          (srfi 69)
          (tmc)
          (tmc core)
          (tmc chan)
          (kbdx event)
          (kbdx checker trace))

  (include "validator.scm"))
