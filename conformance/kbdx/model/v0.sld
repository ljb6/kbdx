(define-library (kbdx model v0)
  (export
    make-binding

    model-reset!
    model-step!
    model-init!)

  (import (scheme base)
          (scheme cxr)
          (srfi 1)
          (tmc)
          (kbdx event)
          (kbdx keymap))

  (include "binder-v0.scm"))
