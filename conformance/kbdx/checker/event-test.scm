(import (scheme base)
        (scheme cxr)
        (srfi 64))

(include "event.scm")

(test-begin "event")

(test-assert "valid input event"
  (ev-valid? (ev-in 1 (act-pk-down 5) (act-pk-up 6))))

(test-assert "valid output kc down/up on distinct keys"
  (ev-valid? (ev-out 2 (act-kc-down 'KC_A) (act-kc-up 'KC_B))))

(test-assert "valid bind and layer actions"
  (ev-valid? (ev-out 3 (act-bind 7 'B1) (act-layer-on 1))))

(test-equal "empty action list invalid"
  #f
  (ev-valid? (ev-in 1)))

(test-equal "conflicting pk down/up invalid"
  #f
  (ev-valid? (ev-in 4 (act-pk-down 9) (act-pk-up 9))))

(test-equal "conflicting kc down/up invalid"
  #f
  (ev-valid? (ev-out 4 (act-kc-down 'KC_A) (act-kc-up 'KC_A))))

(test-equal "bad kc invalid"
  #f
  (ev-valid? (ev-out 5 (act-kc-down 'BAD))))

(test-equal "bad layer invalid"
  #f
  (ev-valid? (ev-out 6 (act-layer-on -1))))

(test-equal "bad tick invalid"
  #f
  (ev-valid? (ev-in 'bad (act-pk-down 1))))

(test-assert "ev-assert-valid raises on invalid"
  (guard (exn
          (else #t))
    (ev-assert-valid (ev-in 7))
    #f))

(test-end "event")
