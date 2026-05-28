;; Binder shim task: bridges generator -> core -> checker via channels.
;;
;; Role:
;; - Reads input frames from `in-core` channel (produced by the generator).
;; - Calls the provided core hooks:
;;     * core-init  : thunk to initialize core state before the loop.
;;     * core-handle-in!: procedure taking one input frame; may call emit!.
;; - Rebinds global emit! so any emit! from the core is forwarded to the
;;   `out-check` channel for the checker to consume.
;; - On channel close, it closes `out-check` and stops (checker will close done).
;;
;; Channel semantics:
;; - Uses (RECV) non-blocking; AWAIT is used only when EMPTY is observed.
;; - Emits 'CLOSED on out-check when in-core closes to let checker finish.
;; - Ignores messages after CLOSED (handled by (tmc chan)).

(define (binder-task core-init core-handle-in! in-core out-check)
  (core-init)
  (let loop ()
    (let ((frame (RECV in-core)))
      (cond
        ((eq? frame 'EMPTY)
         (AWAIT in-core)
         (loop))
        ((eq? frame 'CLOSED)
         (CLOSE out-check)
         (STOP))
        (else
         (let ((orig-emit emit!))
           (set! emit!
                 (lambda (e)
                   (SEND out-check e)
                   e))
           (core-handle-in! frame)
           (set! emit! orig-emit))
         (loop))))))
