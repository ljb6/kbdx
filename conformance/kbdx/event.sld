(define-library (kbdx event)
  (export
    ev-pk-min ev-pk-max
    pk-valid? layer-valid? kc-valid? bind-valid? t-valid?
    ev-in ev-out
    act-pk-down act-pk-up act-kc-down act-kc-up
    act-bind act-layer-on act-layer-off
    ev? ev-in? ev-out?
    ev-kind ev-t ev-actions
    ev-in-down? ev-in-up? ev-pk
    ev-out-down ev-out-up ev-int-bind ev-int-layer-on ev-int-layer-off
    ev-valid? ev-assert-valid)

  (import (scheme base)
          (scheme cxr))
  (include "checker/event.scm"))
