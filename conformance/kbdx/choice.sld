(define-library (kbdx choice)
  (export
    choose-one
    choose-int
    choose-distinct-keys
    remove-keys)

  (import (scheme base)
          (srfi 1)
          (tmc))

  (include "checker/choice.scm"))
