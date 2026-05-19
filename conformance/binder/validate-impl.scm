(import (scheme base)
        (scheme cxr)
        (scheme load)
        (scheme process-context)
        (srfi 1)
        (tmc)
        (tmc chan)
        (tmc cli)
        (kbdx event)
        (kbdx hid)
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

(define (act->kevent-raw act)
  (if (and (pair? act)
           (or (eq? (car act) 'down) (eq? (car act) 'up)))
      (+ (* 2 (cadr act))
         (if (eq? (car act) 'down) 1 0))
      #f))

(define (intent->action intent)
  (let* ((code (intent_keycode intent))
         (kc (keycode->kc-symbol code)))
    (ASSERT kc "not a mapped keycode")
    (if (intent-press intent) (act-kc-down kc) (act-kc-up kc))))

(define (drain-intent-actions intent-rbuf intent)
  (let loop ((acc '()))
    (if (intent_rbuf_pop intent-rbuf intent)
        (if (= (intent-kind intent) INTENT_KIND_KEY)
            (loop (cons (intent->action intent) acc))
            (loop acc))
        (reverse acc))))

(define (kevent-rbuf-push-raw kevs raw)
  (let ((kev (kevent-make)))
    (ASSERT kev "kevent-make failed")
    (kevent-v! kev raw)
    (let ((ok (kevent_rbuf_push kevs kev)))
      (kevent-destroy kev)
      ok)))

;; System-under-test task: feed kevents into core binder and emit resulting actions.
(define (out-task)
  (let* ((bnd (binder_make))
         (kevs (kevent_rbuf_make 128))
         (ints (intent_rbuf_make 128))
         (intent (intent-make)))
    (ASSERT bnd "binder_make failed")
    (ASSERT kevs "kevent_rbuf_make failed")
    (ASSERT ints "intent_rbuf_make failed")
    (binder_reset bnd)
    (kevent_rbuf_clear kevs)
    (intent_rbuf_clear ints)
    (let loop ((cnt 0))
      (let* ((rec (RECV 'gen cnt))
             (ev (car rec))
             (next (cdr rec)))
        (cond
          ((eq? ev 'EMPTY)
           (AWAIT 'gen)
           (loop cnt))
          ((eq? ev 'CLOSED)
           (intent-destroy intent)
           (intent_rbuf_free ints)
           (kevent_rbuf_free kevs)
           (binder_free bnd)
           (CLOSE 'out)
           (STOP))
          (else
            (for-each
              (lambda (act)
                (let ((raw (act->kevent-raw act)))
                  (when raw
                    (ASSERT (kevent-rbuf-push-raw kevs raw)
                            "kevent_rbuf_push failed"))))
              (ev-actions ev))
            (binder_update bnd kevs ints)
            (let ((out-actions (drain-intent-actions ints intent)))
              (ASSERT (not (null? out-actions)) "SUT produced empty output event")
              (let ((out (apply ev-out (ev-t ev) out-actions)))
                (SEND 'out out))
              (loop (if (number? next) next cnt)))))))))

;; Input generator for this validation scenario.
(define (gen-task)
  (let ((events (list (ev-in 0 (act-pk-down 0) (act-pk-down 2))
                      (ev-in 1 (act-pk-up 2))
                      (ev-in 2 (act-pk-down 3)))))
    (for-each (lambda (ev) (SEND 'gen ev)) events)
    (CLOSE 'gen)
    (STOP)))

;; Validator task wiring for implementation-only validation.
(define (validator-task)
  (make-stream-validator-task 'done 'gen 'out input->synthetic-bind-event #f))

;; Broadcast input channel consumed by implementation and validator.
(CHAN 'gen 'BCAST)
;; Broadcast implementation output channel consumed by validator.
(CHAN 'out 'BCAST)
;; Completion channel signaled by validator.
(CHAN 'done)
;; Spawn non-preemptible generator.
(SPAWN (non-preemptible gen-task))
;; Spawn non-preemptible system-under-test task.
(SPAWN (non-preemptible out-task))
;; Spawn non-preemptible validator task.
(SPAWN (non-preemptible validator-task))
;; Validation succeeds once validator reaches final state.
(POSTCONDITION
  (eq? (RECV 'done) 'CLOSED))

;; DSO path used to load generated chibi-ffi bindings for core symbols.
(define dso
  #f)

;; CLI entrypoint: run full model-checker exploration for this harness.
(with-cli/rest
  rest
  (when (not (= (length rest) 1))
    (error "usage: validate-impl.scm [tmc-options] -- <ffi-dso>"))
  (set! dso (car rest))
  ;; Load FFI definitions and native bindings into this Scheme process.
  (load dso)
  (EXPLORE))
