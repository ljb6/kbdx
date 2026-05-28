(define-library (kbdx event)
  (export
    pk-min pk-max clock-modulus
    pk-valid? layer-valid? kc-valid? bind-valid?
    action-name-valid? action-arg-valid? ts-valid?
    type? ensure-type tagged-list?
    make-frame make-event
    filter-events observable-output
    input-event? output-event?
    frame? assert-frame
    frame-kind frame-ts frame-events
    event-op event-pk
    input-frame? output-frame?)

  (import (scheme base)
          (tmc)
          (scheme cxr))
  (include "event.scm"))
