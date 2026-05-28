(define-library (kbdx checker stream)
  (export
    send-observable-intents
    recv-pair)

  (import (scheme base)
          (kbdx event)
          (tmc chan))

  (include "stream.scm"))
