(import (scheme base))

;; Pure Scheme TWI model.
;;
;; This preserves the low-level TWI API shape from twi.h as closely as is
;; reasonable in Scheme:
;; - operations return a status byte
;; - read operations accept an ignored "output pointer" slot
;; - read bytes are exposed through `twi-model-last-read-byte`
;;
;; The model is intentionally simple: callers preload a queue of statuses and
;; read bytes, and every operation consumes from that queue in order.

(define twi-model-log-state '())
(define twi-model-statuses-state '())
(define twi-model-reads-state '())
(define twi-model-last-read-byte-state 0)

(define (twi-model-reset!)
  (set! twi-model-log-state '())
  (set! twi-model-statuses-state '())
  (set! twi-model-reads-state '())
  (set! twi-model-last-read-byte-state 0))

(define (twi-model-log)
  twi-model-log-state)

(define (twi-model-last-read-byte)
  twi-model-last-read-byte-state)

(define (twi-model-push-status! status)
  (set! twi-model-statuses-state
        (append twi-model-statuses-state (list status))))

(define (twi-model-push-read-byte! byte)
  (set! twi-model-reads-state
        (append twi-model-reads-state (list byte))))

(define (twi-model-record! entry)
  (set! twi-model-log-state (append twi-model-log-state (list entry))))

(define (twi-model-pop-status!)
  (if (null? twi-model-statuses-state)
      0
      (let ((status (car twi-model-statuses-state)))
        (set! twi-model-statuses-state (cdr twi-model-statuses-state))
        status)))

(define (twi-model-pop-read-byte!)
  (if (null? twi-model-reads-state)
      0
      (let ((byte (car twi-model-reads-state)))
        (set! twi-model-reads-state (cdr twi-model-reads-state))
        byte)))

(define (twi_init)
  (twi-model-record! '(twi_init)))

(define (twi_start)
  (twi-model-record! '(twi_start))
  (twi-model-pop-status!))

(define (twi_write byte)
  (twi-model-record! (list 'twi_write byte))
  (twi-model-pop-status!))

(define (twi_read_ack _out)
  (let ((byte (twi-model-pop-read-byte!)))
    (set! twi-model-last-read-byte-state byte)
    (twi-model-record! (list 'twi_read_ack byte))
    (twi-model-pop-status!)))

(define (twi_read_nack _out)
  (let ((byte (twi-model-pop-read-byte!)))
    (set! twi-model-last-read-byte-state byte)
    (twi-model-record! (list 'twi_read_nack byte))
    (twi-model-pop-status!)))

(define (twi_stop)
  (twi-model-record! '(twi_stop)))

(define (twi_write_regs addr7 reg data len)
  (let ((rc (twi_start)))
    (if (not (= rc 0))
        (begin (twi_stop) rc)
        (let ((rc (twi_write (* addr7 2))))
          (if (not (= rc 0))
              (begin (twi_stop) rc)
              (let ((rc (twi_write reg)))
                (if (not (= rc 0))
                    (begin (twi_stop) rc)
                    (let loop ((i 0))
                      (if (>= i len)
                          (begin (twi_stop) 0)
                          (let ((rc (twi_write (list-ref data i))))
                            (if (not (= rc 0))
                                (begin (twi_stop) rc)
                                (loop (+ i 1)))))))))))))

(define (twi_write_reg8 addr7 reg value)
  (twi_write_regs addr7 reg (list value) 1))

(define (twi_read_reg8 addr7 reg _out)
  (let ((rc (twi_start)))
    (if (not (= rc 0))
        (begin (twi_stop) rc)
        (let ((rc (twi_write (* addr7 2))))
          (if (not (= rc 0))
              (begin (twi_stop) rc)
              (let ((rc (twi_write reg)))
                (if (not (= rc 0))
                    (begin (twi_stop) rc)
                    (let ((rc (twi_start)))
                      (if (not (= rc 0))
                          (begin (twi_stop) rc)
                          (let ((rc (twi_write (+ (* addr7 2) 1))))
                            (if (not (= rc 0))
                                (begin (twi_stop) rc)
                                (let ((rc (twi_read_nack _out)))
                                  (twi_stop)
                                  rc))))))))))))
