(define-library (kbdx core)
  (export
    make-binding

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
