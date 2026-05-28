(define-library (kbdx event)
  (export
    pk-min pk-max clock-modulus
    pk-valid? layer-valid? kc-valid? uid-valid?
    action-name-valid? action-arg-valid? ts-valid?
    type? ensure-type tagged-list?
    make-frame make-event
    filter-events observable-intents
    edge-event? intent-event? trace-event? output-event?
    frame? ensure-frame
    frame-kind frame-ts frame-events
    event-op event-pk
    input-frame? output-frame?)

  (import (scheme base)
          (tmc)
          (scheme cxr))
  (include "event.scm"))
