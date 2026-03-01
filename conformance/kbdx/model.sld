(define-library (kbdx model)
  (export
    bind-kc
    bind-mo
    bind-trns
    bind-noop

    model-reset!
    model-step!
    model-init!
    model-handle-in!)

  (import (scheme base)
          (scheme cxr)
          (srfi 1)
          (tmc)
          (kbdx event)
          (kbdx keymap)
          (kbdx validator))

  (include "model/binder.scm"))
