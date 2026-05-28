(define-library (kbdx adapter binder)
  (export
    binder-task)

  (import (scheme base)
          (tmc)
          (tmc chan)
          (kbdx checker validator))

  (include "binder.scm"))
