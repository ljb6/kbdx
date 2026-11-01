(define-library (kbdx model)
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

  (include "model/v2.scm"))
