(define-library (kbdx checker stream)
  (export
    send-observable-output
    recv-pair)

  (import (scheme base)
          (kbdx event)
          (tmc chan))

  (include "stream.scm"))
