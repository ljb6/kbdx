(define-library (kbdx aliases)
  (export
    define-alias
    kbdx-register-alias!
    kbdx-register-alias-group!
    lookup-alias
    alias->binding)

  (import (scheme base)
          (scheme char)
          (kbdx alias-catalog)
          (kbdx generator))

  (include "aliases.scm"))
