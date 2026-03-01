(define-library (kbdx binder)
  (export
    binder-task)

  (import (scheme base)
          (tmc)
          (tmc chan)
          (kbdx validator))

  (include "checker/binder.scm"))
