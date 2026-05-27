(define-library (kbdx adapter)
  (export
    filter-actions
    observable-output
    send-observable-output
    recv-pair
    act->kevent-raw
    make-intent->event-action
    drain-intent-actions)

  (import (scheme base)
          (scheme cxr)
          (srfi 1)
          (tmc)
          (tmc chan)
          (kbdx event)
          (kbdx hid))

  (include "checker/adapter.scm"))
