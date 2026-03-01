(define-library (kbdx trace)
  (export
    trace-init!
    trace-push!
    trace->list)

  (import (scheme base)
          (tmc))

  (include "checker/trace.scm"))
