(define-library (kbdx adapter ffi)
  (export
    edge-event->edge-byte
    make-intent->event
    drain-intent-events)

  (import (scheme base)
          (scheme cxr)
          (tmc)
          (kbdx event)
          (kbdx hid))

  (include "ffi.scm"))
