(define-library (kbdx core)
  (export
    bind-kc
    bind-mo
    bind-trns
    bind-noop

    core-init!
    core-handle-in!)

  (import (scheme base)
          (scheme cxr)
          (srfi 1)
          (tmc)
          (kbdx event)
          (kbdx keymap)
          (kbdx validator))

  (include "checker/core.scm"))
