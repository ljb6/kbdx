(define-library (kbdx alias-catalog)
  (export
    kbdx-built-in-alias-patterns
    kbdx-key-names
    kbdx-built-in-aliases
    kbdx-modifier-names
    kbdx-alias-groups
    kbdx-alias-group-ref
    kbdx-catalog-clear-runtime-aliases!
    kbdx-catalog-register-alias!
    kbdx-catalog-register-alias-group!
    kbdx-catalog-runtime-aliases
    kbdx-catalog-runtime-alias-groups)

  (import (scheme base))

  (include "alias-catalog.scm"))
