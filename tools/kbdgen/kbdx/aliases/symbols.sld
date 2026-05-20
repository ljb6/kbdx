(define-library (kbdx aliases symbols)
  (export)

  (import (scheme base)
          (kbdx aliases))

  (begin
    (kbdx-register-alias-group! 'symbols)))
