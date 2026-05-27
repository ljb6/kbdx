(import (scheme base)
        (scheme cxr)
        (srfi 64)
        (tmc))

(include "event.scm")

(test-begin "event")

(test-assert "valid input event"
  (ev-valid? (make-frame 'in 1
                         (list (make-event 'down 5)
                               (make-event 'up 6)))))

(test-assert "valid empty input frame"
  (ev-valid? (make-frame 'in 1 '())))

(test-assert "valid output kc down/up on distinct keys"
  (ev-valid? (make-frame 'out 2
                         (list (make-event 'down 'KC_A)
                               (make-event 'up 'KC_B)))))

(test-assert "valid bind and layer actions"
  (ev-valid? (make-frame 'out 3
                         (list (make-event 'bind 7 'B1)
                               (make-event 'add 1)))))

(test-assert "valid output action down/up"
  (ev-valid? (make-frame 'out 3
                         (list (make-event 'action 'down 'test_action 17)
                               (make-event 'action 'up 'test_action 17)))))

(test-equal "valid empty output frame"
  #t
  (ev-valid? (make-frame 'out 1 '())))

(test-equal "conflicting pk down/up invalid"
  #f
  (ev-valid? (make-frame 'in 4
                         (list (make-event 'down 9)
                               (make-event 'up 9)))))

(test-equal "same-frame kc tap valid"
  #t
  (ev-valid? (make-frame 'out 4
                         (list (make-event 'down 'KC_A)
                               (make-event 'up 'KC_A)))))

(test-equal "bad kc invalid"
  #f
  (ev-valid? (make-frame 'out 5 (list (make-event 'down 'BAD)))))

(test-equal "bad layer invalid"
  #f
  (ev-valid? (make-frame 'out 6 (list (make-event 'add -1)))))

(test-equal "bad action name invalid"
  #f
  (ev-valid? (make-frame 'out 6
                         (list (make-event 'action 'down "test_action" 17)))))

(test-equal "bad action operation invalid"
  #f
  (ev-valid? (make-frame 'out 6
                         (list (make-event 'action 'tap 'test_action 17)))))

(test-equal "bad frame time invalid"
  #f
  (ev-valid? (make-frame 'in 'bad (list (make-event 'down 1)))))

(test-equal "negative frame time invalid"
  #f
  (ev-valid? (make-frame 'in -1 (list (make-event 'down 1)))))

(test-equal "frame time outside clock domain invalid"
  #f
  (ev-valid? (make-frame 'in 65536 (list (make-event 'down 1)))))

(test-assert "ev-assert-valid raises on invalid"
  (guard (exn
          (else #t))
    (ev-assert-valid (make-frame 'out 7 (list (make-event 'down 'BAD))))
    #f))

(test-end "event")
