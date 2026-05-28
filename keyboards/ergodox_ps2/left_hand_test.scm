(import (scheme base)
        (scheme load)
        (scheme process-context)
        (srfi 64)
        (tmc)
        (tmc report))

(load "models/twi.scm")

(define (load-harness-lib!)
  (let ((args (command-line)))
    (when (< (length args) 2)
      (error "usage: left-hand-test.scm <ffi-dylib>"))
    (load (cadr args))))

(define-syntax mock
  (syntax-rules ()
    ((_ c-name scheme-proc)
     (mockoto_mock (symbol->string 'c-name)
                   (symbol->string 'scheme-proc)))))

(define (model-read-nack)
  (twi_read_nack #f))

(define (model-read-reg8 addr7 reg)
  (twi_read_reg8 addr7 reg #f))

(define (install-hooks)
  (mock twi_init twi_init)
  (mock twi_start twi_start)
  (mock twi_write twi_write)
  (mock twi_read_ack hook-read-ack)
  (mock twi_read_nack hook-read-nack)
  (mock twi_stop twi_stop)
  (mock twi_write_regs twi_write_regs)
  (mock twi_write_reg8 twi_write_reg8)
  (mock twi_read_reg8 hook-read-reg8))

(define (hook-read-ack out)
  (let ((rc (twi_read_ack #f)))
    (u8write! out (twi-model-last-read-byte))
    rc))

(define (hook-read-nack out)
  (let ((rc (model-read-nack)))
    (u8write! out (twi-model-last-read-byte))
    rc))

(define (hook-read-reg8 addr7 reg out)
  (let ((rc (model-read-reg8 addr7 reg)))
    (u8write! out (twi-model-last-read-byte))
    rc))

(define (ensure-log expected)
  (ASSERT (equal? (twi-model-log) expected) expected))

(define (push-statuses! . xs)
  (for-each twi-model-push-status! xs))

(define (prepare-left-hand!)
  (push-statuses!
    0 0 0 0 0
    0 0 0 0 0
    0 0 0 0 0
    0 0 0 0 0)
  (ASSERT (= (left_hand_init) 0) 'prep-ready))

(define (run-left-hand-init-test)
  (install-hooks)
  (left_hand_reset)
  (twi-model-reset!)
  (let ((scenario (CHOOSE 'first 'second 'third 'fourth 'success)))
    (twi-model-push-status! (if (eq? scenario 'first) #x11 0))
    (twi-model-push-status! 0)
    (twi-model-push-status! 0)
    (twi-model-push-status! 0)
    (twi-model-push-status! 0)
    (twi-model-push-status! (if (eq? scenario 'second) #x22 0))
    (twi-model-push-status! 0)
    (twi-model-push-status! 0)
    (twi-model-push-status! 0)
    (twi-model-push-status! 0)
    (twi-model-push-status! (if (eq? scenario 'third) #x33 0))
    (twi-model-push-status! 0)
    (twi-model-push-status! 0)
    (twi-model-push-status! 0)
    (twi-model-push-status! 0)
    (twi-model-push-status! (if (eq? scenario 'fourth) #x44 0))
    (twi-model-push-status! 0)
    (twi-model-push-status! 0)
    (twi-model-push-status! 0)
    (twi-model-push-status! 0)
    (let ((rc (left_hand_init)))
      (cond
        ((eq? scenario 'first)
         (ASSERT (= rc #xFF) 'init-first-fails)
         (ASSERT (not (left_hand_ready)) 'init-first-not-ready)
         (ensure-log '((twi_init) (twi_start) (twi_stop))))
        ((eq? scenario 'second)
         (ASSERT (= rc #xFF) 'init-second-fails)
         (ASSERT (not (left_hand_ready)) 'init-second-not-ready)
         (ASSERT (= (length (twi-model-log)) 9) 'init-second-log-len))
        ((eq? scenario 'third)
         (ASSERT (= rc #xFF) 'init-third-fails)
         (ASSERT (not (left_hand_ready)) 'init-third-not-ready)
         (ASSERT (= (length (twi-model-log)) 15) 'init-third-log-len))
        ((eq? scenario 'fourth)
         (ASSERT (= rc #xFF) 'init-fourth-fails)
         (ASSERT (not (left_hand_ready)) 'init-fourth-not-ready)
         (ASSERT (= (length (twi-model-log)) 21) 'init-fourth-log-len))
        (else
          (ASSERT (= rc 0) 'init-success)
          (ASSERT (left_hand_ready) 'init-ready)
          (ASSERT (equal? (car (twi-model-log)) '(twi_init)) 'init-calls-twi-init)
          (ASSERT (= (length (twi-model-log)) 25) 'init-success-log-len))))
    #t))

(define (run-left-hand-read-test)
  (install-hooks)
  (left_hand_reset)
  (twi-model-reset!)
  (let ((scenario (CHOOSE 'not-ready 'bad-col 'drive 'read 'success)))
    (if (eq? scenario 'not-ready)
        (begin
          (ASSERT (= (left_hand_read_col 0) #xFF) 'not-ready-value)
          (ensure-log '()))
        (begin
          (prepare-left-hand!)
          (cond
            ((eq? scenario 'bad-col)
             (ASSERT (= (left_hand_read_col 7) #xFF) 'bad-col-value)
             (ASSERT (= (length (twi-model-log)) 25) 'bad-col-no-extra-log))
            (else
              (twi-model-reset!)
              (push-statuses! 0 0 0 (if (eq? scenario 'drive) #x44 0) 0 0)
              (twi-model-push-read-byte! (if (eq? scenario 'read) #x5A #xA5))
              (twi-model-push-status! (if (eq? scenario 'read) #x55 0))
              (let ((value (left_hand_read_col 3)))
                (cond
                  ((eq? scenario 'drive)
                   (ASSERT (= value #xFF) 'drive-fails)
                   (ensure-log
                     '((twi_start)
                       (twi_write 64)
                       (twi_write 18)
                       (twi_write 247)
                       (twi_stop))))
                  ((eq? scenario 'read)
                   (ASSERT (= value #xFF) 'read-fails)
                   (ensure-log
                     '((twi_start)
                       (twi_write 64)
                       (twi_write 18)
                       (twi_write 247)
                       (twi_start)
                       (twi_write 65)
                       (twi_read_nack 90)
                       (twi_stop))))
                  (else
                    (ASSERT (= value #xA5) 'read-success)
                    (ensure-log
                      '((twi_start)
                        (twi_write 64)
                        (twi_write 18)
                        (twi_write 247)
                        (twi_start)
                        (twi_write 65)
                        (twi_read_nack 165)
                        (twi_stop))))))))))
    #t))

(define (run-left-hand-release-test)
  (install-hooks)
  (left_hand_reset)
  (twi-model-reset!)
  (let ((scenario (CHOOSE 'not-ready 'write-fails 'success)))
    (cond
      ((eq? scenario 'not-ready)
       (ASSERT (= (left_hand_release) 0) 'release-not-ready)
       (ensure-log '()))
      (else
        (prepare-left-hand!)
        (twi-model-reset!)
        (push-statuses! 0 0 0 (if (eq? scenario 'write-fails) #x66 0))
        (let ((rc (left_hand_release)))
          (cond
            ((eq? scenario 'write-fails)
             (ASSERT (= rc #xFF) 'release-fails)
             (ASSERT (left_hand_ready) 'release-stays-ready)
             (ensure-log
               '((twi_start)
                 (twi_write 64)
                 (twi_write 18)
                 (twi_write 255)
                 (twi_stop))))
            (else
              (ASSERT (= rc 0) 'release-success)
              (ASSERT (not (left_hand_ready)) 'release-clears-ready)
              (ensure-log
                '((twi_start)
                  (twi_write 64)
                  (twi_write 18)
                  (twi_write 255)
                  (twi_stop))))))))
    #t))

(load-harness-lib!)

(test-begin "left-hand")
(test-assert "left_hand init drives expected TWI transaction semantics"
             (begin
               (EXPLORE
                 (SPAWN (run-left-hand-init-test)))
               #t))
(test-assert "left_hand read-column drives expected TWI transaction semantics"
             (begin
               (EXPLORE
                 (SPAWN (run-left-hand-read-test)))
               #t))
(test-assert "left_hand release drives expected TWI transaction semantics"
             (begin
               (EXPLORE
                 (SPAWN (run-left-hand-release-test)))
               #t))
(test-end "left-hand")
