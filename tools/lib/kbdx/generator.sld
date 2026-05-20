(define-library (kbdx generator)
  (export
    keyboard
    kbdx-main
    layout-parser
    kbdx-default-alias->binding

    kbdx-register-layer-handler!
    kbdx-register-template-layer-handler!
    kbdx-template-collect-slot-aliases
    kbdx-template-collect-slot-bindings
    kbdx-apply-slot-bindings!

    ascii-upper
    binding-none?
    ensure-int
    ensure-list
    ensure-symbol
    ensure-layer-name
    normalize-binding
    die)

  (import (scheme base)
          (scheme char)
          (scheme cxr)
          (scheme file)
          (scheme load)
          (scheme process-context)
          (scheme read)
          (scheme write)
          (srfi 166)
          (kbdx alias-catalog))

  (include "generator.scm"))
