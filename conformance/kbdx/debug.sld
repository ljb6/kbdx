(define-library (kbdx debug)
  (export
    kb-assert

    kb-repro-set-token!
    kb-repro-begin-execution!
    kb-repro-token
    kb-choose1

    kb-last-failure
    kb-last-failure-trace
    kb-last-failure-repro
    kb-last-failure-message
    kb-clear-last-failure!)

  (import (scheme base)
          (scheme cxr)
          (scheme write)
          (tmc)
          (kbdx trace))

  (include "checker/debug.scm"))
