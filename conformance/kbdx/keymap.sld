(define-library (kbdx keymap)
  (export
    keymap-empty
    keymap-bind
    keymap-ref)

  (import (scheme base)
          (srfi 1))
  (include "checker/keymap.scm"))
