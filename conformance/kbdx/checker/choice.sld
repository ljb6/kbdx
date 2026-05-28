(define-library (kbdx checker choice)
  (export
    choose-one
    choose-int
    choose-distinct-keys
    remove-keys)

  (import (scheme base)
          (srfi 1)
          (tmc))

  (include "choice.scm"))
