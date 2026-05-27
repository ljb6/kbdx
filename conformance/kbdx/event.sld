(define-library (kbdx event)
  (export
    ev-pk-min ev-pk-max
    pk-valid? layer-valid? kc-valid? bind-valid?
    action-name-valid? action-arg-valid? ts-valid?
    type? ensure-type
    make-frame make-event
    ev? ev-in? ev-out?
    frame-kind frame-ts frame-events
	    event-op event-pk
	    input-frame? output-frame?
	    ev-in-down? ev-in-up? ev-pk
    ev-valid? ev-assert-valid)

  (import (scheme base)
          (tmc)
          (scheme cxr))
  (include "checker/event.scm"))
