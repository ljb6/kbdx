(import (scheme base)
        (scheme load)
        (scheme process-context)
        (srfi 64))

(define (load-test-lib!)
  (let ((args (command-line)))
    (when (< (length args) 2)
      (error "usage: actions_test.scm <ffi-dylib>"))
    (load (cadr args))))

(define (run-duplicate-shift-test)
  (let ((intent (intent-make)))
    (define (apply-mod down mods)
      (intent_set_mod intent down mods)
      (apply_intent #f intent))
    (keyboard_modifier_keys_set 0)
    (run-duplicate-shift-test/intent apply-mod)
    (intent-destroy intent)))

(define (run-key-tap-report-test)
  (let ((intents (intent_rbuf_make 4))
        (intent (intent-make)))
    (keyboard_modifier_keys_set 0)
    (mockoto_usb_keyboard_send_called)
    (intent_set_key intent #t KEY_A)
    (test-assert "push key down intent"
                 (intent_rbuf_push intents intent))
    (intent_set_key intent #f KEY_A)
    (test-assert "push key up intent"
                 (intent_rbuf_push intents intent))
    (apply_intents #f intents)
    (test-equal "tap sends both key-down and key-up reports"
                2
                (mockoto_usb_keyboard_send_called))
    (intent-destroy intent)
    (intent_rbuf_free intents)))

(define (run-key-chord-report-test)
  (let ((intents (intent_rbuf_make 4))
        (intent (intent-make)))
    (keyboard_modifier_keys_set 0)
    (mockoto_usb_keyboard_send_called)
    (intent_set_key intent #t KEY_A)
    (test-assert "push first chord key"
                 (intent_rbuf_push intents intent))
    (intent_set_key intent #t KEY_B)
    (test-assert "push second chord key"
                 (intent_rbuf_push intents intent))
    (apply_intents #f intents)
    (test-equal "chord presses coalesce into one report"
                1
                (mockoto_usb_keyboard_send_called))
    (intent-destroy intent)
    (intent_rbuf_free intents)))

(define (run-duplicate-shift-test/intent apply-mod)
  (let ((shift MOD_SHIFT))
    (test-assert "first shift press changes report"
                 (apply-mod #t shift))
    (test-equal "first shift press sets shift"
                shift
                (keyboard_modifier_keys_current))

    (test-assert "second shift press leaves report unchanged"
                 (not (apply-mod #t shift)))
    (test-equal "second shift press keeps shift"
                shift
                (keyboard_modifier_keys_current))

    (test-assert "first shift release leaves report unchanged"
                 (not (apply-mod #f shift)))
    (test-equal "first shift release keeps shift while duplicate is held"
                shift
                (keyboard_modifier_keys_current))

    (test-assert "second shift release changes report"
                 (apply-mod #f shift))
    (test-equal "second shift release clears shift"
                0
                (keyboard_modifier_keys_current))))

(load-test-lib!)

(test-begin "actions")
(run-duplicate-shift-test)
(run-key-tap-report-test)
(run-key-chord-report-test)
(test-end "actions")
