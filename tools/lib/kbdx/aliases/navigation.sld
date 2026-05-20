(define-library (kbdx aliases navigation)
  (export)

  (import (scheme base)
          (kbdx aliases))

  (begin
    (kbdx-register-alias-group! 'navigation)))
