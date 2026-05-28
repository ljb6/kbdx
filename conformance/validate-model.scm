(import (scheme base)
        (scheme cxr)
        (srfi 1)
        (tmc)
        (tmc chan)
        (tmc cli)
        (kbdx event)
        (kbdx keymap)
        (kbdx model)
        (kbdx tmc)
        (kbdx checker validator))

;; -----------------------------------------------------------------------------
;; Generic Validator Hooks
;; -----------------------------------------------------------------------------

;; Hook required by validator integration; no-op for this validation check.
(define (kb-repro-begin-execution!) #t)

;; Deterministic choice helper used by validator when choices exist.
(define (kb-choose1 md options)
  (if (null? options) (error "kb-choose1: empty" md) (car options)))

;; Event emission hook for debug pipelines; identity in this validation check.
(define (emit! frame) frame)

;; Trace push hook for debug pipelines; disabled here.
(define (trace-push! frame) #t)

;; Trace init hook for debug pipelines; disabled here.
(define (trace-init!) #t)

;; Trace readback hook; no traces collected in this validation check.
(define (trace->list) '())

(define BINDER_TEST_LAYOUT_BINDINGS
  (list (cons 0 (make-binding 'kc 'KC_A))
        (cons 2 (make-binding 'kc 'KC_B))
        (cons 3 (make-binding 'kc 'KC_C))))

(define (make-binder-test-keymap)
  (fold (lambda (entry km)
          (keymap-bind km 0 (car entry) (cdr entry)))
        (keymap-empty)
        BINDER_TEST_LAYOUT_BINDINGS))

;; Model output task: run pure model for the fixed validation input stream.
(define (out-task)
  (let* ((model-km (make-binder-test-keymap)))
    (model-reset! model-km)
    (let loop ((cnt 0))
      (let* ((rec (RECV 'gen cnt))
             (frame (car rec))
             (next (cdr rec)))
        (cond
          ((eq? frame 'EMPTY)
           (AWAIT 'gen)
           (loop cnt))
          ((eq? frame 'CLOSED)
           (CLOSE 'out)
           (STOP))
          (else
            (SEND 'out (model-step! frame))
            (loop (if (number? next) next cnt))))))))

;; Input generator for this validation scenario.
(define (gen-task)
  (let ((events (list (make-frame 'in 0
                                  (list (make-event 'press 0)
                                        (make-event 'press 2)))
                      (make-frame 'in 1 (list (make-event 'release 2)))
                      (make-frame 'in 2 (list (make-event 'press 3))))))
    (for-each (lambda (frame) (SEND 'gen frame)) events)
    (CLOSE 'gen)
    (STOP)))

;; Validator task wiring for model-only validation.
(define (validator-task*)
  (make-stream-validator-task 'done 'gen 'out #f #t))

;; Broadcast input channel consumed by model and validator.
(CHAN 'gen 'BCAST)
;; Broadcast output channel consumed by validator.
(CHAN 'out 'BCAST)
;; Completion channel signaled by validator.
(CHAN 'done)
;; Start non-preemptible tasks.
(START-TASK gen-task)
(START-TASK out-task)
(START-TASK validator-task*)
;; Validation succeeds once validator reaches final state.
(POSTCONDITION
  (eq? (RECV 'done) 'CLOSED))

;; CLI entrypoint: run full model-checker exploration for this validation check.
(with-cli (EXPLORE))
