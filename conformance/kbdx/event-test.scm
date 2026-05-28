(import (scheme base)
        (scheme cxr)
        (srfi 64)
        (tmc)
        (kbdx event))

(test-begin "event")

(test-assert "valid input frame"
  (frame? (make-frame 'in 1
                      (list (make-event 'press 5)
                            (make-event 'release 6)))))

(test-assert "valid empty input frame"
  (frame? (make-frame 'in 1 '())))

(test-assert "valid output kc down/up on distinct keys"
  (frame? (make-frame 'out 2
                      (list (make-event 'down 'KC_A)
                            (make-event 'up 'KC_B)))))

(test-assert "valid latch and layer trace events"
  (frame? (make-frame 'out 3
                      (list (make-event 'latch 7 'L1)
                            (make-event 'add 1)))))

(test-assert "valid output action down/up"
  (frame? (make-frame 'out 3
                      (list (make-event 'action 'down 'test_action 17)
                            (make-event 'action 'up 'test_action 17)))))

(test-equal "valid empty output frame"
  #t
  (frame? (make-frame 'out 1 '())))

(test-equal "conflicting pk press/release invalid"
  #f
  (frame? (make-frame 'in 4
                      (list (make-event 'press 9)
                            (make-event 'release 9)))))

(test-equal "same-frame kc tap valid"
  #t
  (frame? (make-frame 'out 4
                      (list (make-event 'down 'KC_A)
                            (make-event 'up 'KC_A)))))

(test-equal "bad kc invalid"
  #f
  (frame? (make-frame 'out 5 (list (make-event 'down 'BAD)))))

(test-equal "bad layer invalid"
  #f
  (frame? (make-frame 'out 6 (list (make-event 'add -1)))))

(test-equal "bad action name invalid"
  #f
  (frame? (make-frame 'out 6
                      (list (make-event 'action 'down "test_action" 17)))))

(test-equal "bad action operation invalid"
  #f
  (frame? (make-frame 'out 6
                      (list (make-event 'action 'tap 'test_action 17)))))

(test-equal "bad frame time invalid"
  #f
  (frame? (make-frame 'in 'bad (list (make-event 'press 1)))))

(test-equal "negative frame time invalid"
  #f
  (frame? (make-frame 'in -1 (list (make-event 'press 1)))))

(test-equal "frame time outside clock domain invalid"
  #f
  (frame? (make-frame 'in 65536 (list (make-event 'press 1)))))

(test-assert "ensure-frame raises on invalid"
  (guard (exn
          (else #t))
    (ensure-frame (make-frame 'out 7 (list (make-event 'down 'BAD))))
    #f))

(test-end "event")
