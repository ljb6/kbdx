(define-library (kbdx adapter ffi)
  (export
    input-event->kevent-raw
    make-intent->event
    drain-intent-events)

  (import (scheme base)
          (scheme cxr)
          (tmc)
          (kbdx event)
          (kbdx hid))

  (include "ffi.scm"))
