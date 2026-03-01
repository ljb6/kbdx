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
        (kbdx validator))

;; -----------------------------------------------------------------------------
;; Generic Validator Hooks
;; -----------------------------------------------------------------------------

;; Hook required by validator integration; no-op for this harness.
(define (kb-repro-begin-execution!) #t)

;; Deterministic choice helper used by validator when choices exist.
(define (kb-choose1 md options)
  (if (null? options) (error "kb-choose1: empty" md) (car options)))

;; Event emission hook for debug pipelines; identity in this harness.
(define (emit! ev) ev)

;; Trace push hook for debug pipelines; disabled here.
(define (trace-push! ev) #t)

;; Trace init hook for debug pipelines; disabled here.
(define (trace-init!) #t)

;; Trace readback hook; no traces collected in this harness.
(define (trace->list) '())

(define BINDER_TEST_LAYOUT_KCS
  '((0 . KC_A)
    (2 . KC_B)
    (3 . KC_C)))

(define (make-binder-test-keymap)
  (fold (lambda (entry km)
          (keymap-bind km 0 (car entry) (bind-kc (cdr entry))))
        (keymap-empty)
        BINDER_TEST_LAYOUT_KCS))

;; Model output task: run pure model for the fixed validation input stream.
(define (out-task)
  (let* ((model-km (make-binder-test-keymap)))
    (model-reset! model-km)
    (let loop ((cnt 0))
      (let* ((rec (RECV 'gen cnt))
             (ev (car rec))
             (next (cdr rec)))
        (cond
          ((eq? ev 'EMPTY)
           (AWAIT 'gen)
           (loop cnt))
          ((eq? ev 'CLOSED)
           (CLOSE 'out)
           (STOP))
          (else
            (let* ((r (model-step! (list ev)))
                   (status (vector-ref r 0))
                   (outs (vector-ref r 1))
                   (msg (vector-ref r 2)))
              (cond
                ((eq? status 'ok)
                 (for-each (lambda (e) (SEND 'out e)) outs)
                 (loop (if (number? next) next cnt)))
                (else
                  (error "model failure" status msg))))))))))

;; Input generator for this validation scenario.
(define (gen-task)
  (let ((events (list (ev-in 0 (act-pk-down 0) (act-pk-down 2))
                      (ev-in 1 (act-pk-up 2))
                      (ev-in 2 (act-pk-down 3)))))
    (for-each (lambda (ev) (SEND 'gen ev)) events)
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
;; Spawn generator.
(SPAWN gen-task)
;; Spawn non-preemptible model output task.
(SPAWN (non-preemptible out-task))
;; Spawn non-preemptible validator task.
(SPAWN (non-preemptible validator-task*))
;; Validation succeeds once validator reaches final state.
(POSTCONDITION
  (eq? (RECV 'done) 'CLOSED))

;; CLI entrypoint: run full model-checker exploration for this harness.
(with-cli (EXPLORE))
