(import (scheme base)
        (scheme cxr)
        (scheme load)
        (scheme process-context)
        (srfi 1)
        (tmc)
        (tmc chan)
        (tmc cli)
        (kbdx adapter ffi)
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

(define (edge-rbuf-push-byte edges byte)
  (let ((edge (edge-make)))
    (ASSERT edge "edge-make failed")
    (edge-v! edge byte)
    (let ((ok (edge_rbuf_push edges edge)))
      (edge-destroy edge)
      ok)))

;; System-under-test task: feed edges into core binder and emit resulting events.
(define (out-task)
  (let* ((bnd (binder_make))
         (edges (edge_rbuf_make 128))
         (ints (intent_rbuf_make 128))
         (intent (intent-make))
         (intent->event
          (make-intent->event intent-kind
                              intent-down
                              intent_keycode
                              intent_mods
                              intent_action_name_hash
                              intent_action_arg_u16
                              INTENT_KIND_KEY
                              INTENT_KIND_MOD
                              INTENT_KIND_ACTION
                              (lambda (_hash) #f))))
    (ASSERT bnd "binder_make failed")
    (ASSERT edges "edge_rbuf_make failed")
    (ASSERT ints "intent_rbuf_make failed")
    (binder_reset bnd)
    (edge_rbuf_clear edges)
    (intent_rbuf_clear ints)
    (let loop ((cnt 0))
      (let* ((rec (RECV 'gen cnt))
             (frame (car rec))
             (next (cdr rec)))
        (cond
          ((eq? frame 'EMPTY)
           (AWAIT 'gen)
           (loop cnt))
          ((eq? frame 'CLOSED)
           (intent-destroy intent)
           (intent_rbuf_free ints)
           (edge_rbuf_free edges)
           (binder_free bnd)
           (CLOSE 'out)
           (STOP))
          (else
            (for-each
              (lambda (event)
                (let ((byte (edge-event->edge-byte event)))
                  (when byte
                    (ASSERT (edge-rbuf-push-byte edges byte)
                            "edge_rbuf_push failed"))))
              (frame-events frame))
            (binder_update bnd edges ints)
            (let ((out-events
                   (drain-intent-events intent_rbuf_pop
                                        ints
                                        intent
                                        intent->event)))
              (let ((out (make-frame 'out (frame-ts frame) out-events)))
                (SEND 'out out))
              (loop (if (number? next) next cnt)))))))))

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

;; Validator task wiring for implementation-only validation.
(define (validator-task)
  (make-stream-validator-task 'done 'gen 'out input->synthetic-latch-frame #f))

;; Broadcast input channel consumed by implementation and validator.
(CHAN 'gen 'BCAST)
;; Broadcast implementation output channel consumed by validator.
(CHAN 'out 'BCAST)
;; Completion channel signaled by validator.
(CHAN 'done)
;; Start non-preemptible tasks.
(START-TASK gen-task)
(START-TASK out-task)
(START-TASK validator-task)
;; Validation succeeds once validator reaches final state.
(POSTCONDITION
  (eq? (RECV 'done) 'CLOSED))

;; DSO path used to load generated chibi-ffi bindings for core symbols.
(define dso
  #f)

;; CLI entrypoint: run full model-checker exploration for this validation check.
(with-cli/rest
  rest
  (when (not (= (length rest) 1))
    (error "usage: validate-impl.scm [tmc-options] -- <ffi-dso>"))
  (set! dso (car rest))
  ;; Load FFI definitions and native bindings into this Scheme process.
  (load dso)
  (EXPLORE))
