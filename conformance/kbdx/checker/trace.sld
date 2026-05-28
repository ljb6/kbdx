(define-library (kbdx checker trace)
  (export
    trace-init!
    trace-push!
    trace->list)

  (import (scheme base)
          (tmc))

  (include "trace.scm"))
