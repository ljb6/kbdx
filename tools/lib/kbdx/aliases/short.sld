(define-library (kbdx aliases short)
  (export)

  (import (scheme base)
          (kbdx aliases))

  (begin
    (kbdx-register-alias-group! 'short)))
