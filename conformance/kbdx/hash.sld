(define-library (kbdx hash)
  (export
    fnv1a32)

  (import (scheme base)
          (scheme bitwise))

  (include "checker/hash.scm"))
