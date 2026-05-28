;; Baseline binding language + ideal model firmware (v0).
;;
;; This model is intentionally side-effectful: it keeps its own internal
;; mutable state and exposes a reset!/step! interface suitable for replay-based
;; model checking.
;;
;; The shared frame/event vocabulary is defined in `(kbdx event)`. The model
;; contract is narrower: one call to `model-step!` consumes exactly one input
;; frame and produces exactly one output frame. That output frame may be empty:
;; `(out ts)` explicitly means "the binder emitted nothing for this input
;; frame."
;;
;; This file is also intended to document the baseline semantics:
;; - A physical key press resolves one binding using the currently active layer
;;   stack.
;; - The resolved binding is latched for that physical key until release, so
;;   later layer changes do not change the meaning of the matching release.
;; - A uid identifies one physical press interval. It is opaque; validators use
;;   it to match trace events, not to infer timing.
;; - v0 has only keycode, momentary-layer, transparent, and nop bindings.
;;
;; Bindings are created only with `make-binding`. v0 models these binding forms:
;;
;;     (kc keycode)
;;     (mo layer)
;;     (trns)
;;     (nop)
;;
;; `(kc keycode)` emits keycode press/release events. `(mo layer)` activates a
;; momentary layer while held. `(trns)` delegates resolution to the next active
;; layer. `(nop)` emits no output.
;;
;; Modeled frames and events:
;;
;; - Input frame:
;;     (in ts event ...)
;;   The scanner produces one input frame per scan phase. `ts` is the time of
;;   that phase, and the frame may contain zero physical events.
;;
;; - Input events:
;;     (press pk)
;;     (release pk)
;;   `pk` is a physical key index. In an input frame, `press` and `release`
;;   always mean physical key edges.
;;
;; - Output frame:
;;     (out ts event ...)
;;   `model-step!` returns exactly one output frame for each input frame. `(out
;;   ts)` is explicit empty output.
;;
;; - Output intent events:
;;     (down kc)
;;     (up kc)
;;   `kc` is a keycode symbol. In an output frame, these are keycode press and
;;   release events emitted by keycode bindings.
;;
;; - Output trace events:
;;     (latch pk uid)
;;     (add layer)
;;     (rem layer)
;;   These are not user key output. They expose model/binder state transitions
;;   to the conformance checker: latching a physical press interval to a uid, and
;;   momentary layer activation/deactivation.
;;

;; -----------------------------------------------------------------------------
;; Public interface
;;
;; Symbols defined here and exported by the enclosing library:
;; - make-binding
;; - model-reset!
;; - model-step!
;; - model-init!
;; -----------------------------------------------------------------------------
(define (make-binding sym . xs)
  (cons sym xs))

;; Initialize the model for conformance-driven execution.
(define (model-init! km)
  (model-reset! km))

;; Reset the model to the initial state for a fresh execution.
(define (model-reset! km)
  (set! *model-keymap* km)
  (set! *model-active-layers* '(0))
  (set! *model-latch* '())
  (set! *model-uid-counter* 0)
  #t)

;; Step the model by consuming one input frame.
;;
;; Returns one output frame. Empty output is represented as `(out ts)`, not as
;; absence, so the checker can distinguish "nothing was emitted" from "nothing
;; arrived".
(define (model-step! frame)
  (ensure-type 'in frame)

  (let* ((ts (frame-ts frame))
         (evs (map (lambda (event)
                     (let ((op (event-op event))
                           (pk (event-pk event)))
                       (cond
                         ((eq? op 'press) (step-press! ts pk))
                         ((eq? op 'release) (step-release! ts pk))
                         (else
                           (error "model-step!: expected press/release edge")))))
                (frame-events frame))))
    (make-frame 'out ts (apply append evs))))

;; -----------------------------------------------------------------------------
;; state
;; -----------------------------------------------------------------------------
(define *model-keymap* '())
(define *model-active-layers* '(0)) ; list of active layers (top-first)
(define *model-latch* '())          ; alist pk -> (uid . binding)
(define *model-uid-counter* 0)      ; integer

;; -----------------------------------------------------------------------------
;; binding semantics
;; -----------------------------------------------------------------------------

;; A press edge resolves the binding immediately, assigns a uid to this press
;; interval, records the latch, and then emits the binding press behavior.
(define (step-press! ts pk)
  (let* ((binding (resolve-binding pk))
         (uid (new-uid!)))
    (latch! pk uid binding)
    (cons (make-event 'latch pk uid)
          (evaluate-binding 'down binding))))

;; A release edge must match an existing latch. If the generator asks us to release
;; a key that is not pressed, this execution path is invalid and is discarded
;; with an assume result.
(define (step-release! ts pk)
  (let ((latched (lookup-latched pk)))
    (ASSUME latched)
    (unlatch! pk)
    (evaluate-binding 'up (cdr latched))))

;; Evaluate the press/release semantics of a resolved binding.
;;
;; `op` must be 'down or 'up. Returns the intent events emitted by the binding
;; evaluation; malformed bindings fail fast.
(define (evaluate-binding op b)
  (ASSERT (memq op '(up down)) "evaluate-binding: invalid op")
  (cond
    ((binding-nop? b) '())
    ((binding-kc? b)
     (list (if (eq? op 'down)
               (make-event 'down (binding-kc b))
               (make-event 'up (binding-kc b)))))
    ((binding-mo? b)
     (let* ((L (binding-layer b))
            (layers *model-active-layers*))
       (cond ((eq? op 'down)
              (set! *model-active-layers* (cons L layers))
              (list (make-event 'add L)))
             (else
               (set! *model-active-layers* (remove-layer L layers))
               (list (make-event 'rem L))))))
    (else (error "unknown binding"))))

;; -----------------------------------------------------------------------------
;; binding resolution
;; -----------------------------------------------------------------------------

;; Remove one activation of a momentary layer from the active layer stack.
;;
;; The same layer may appear more than once when two held keys activate it at the
;; same time, e.g. `(1 1 0)`. Releasing one of those keys must remove only the
;; topmost matching activation, leaving the other hold active.
(define (remove-layer layer layers)
  (let loop ((rest layers) (acc '()) (removed? #f))
    (cond
      ((null? rest) (reverse acc))
      ((and (not removed?) (equal? (car rest) layer))
       (loop (cdr rest) acc #t))
      (else (loop (cdr rest) (cons (car rest) acc) removed?)))))

;; Resolve binding for physical key `pk`.
;;
;; Transparent bindings delegate lookup to the next active layer. If every
;; active layer is transparent for this physical key, the key behaves as nop.
(define (resolve-binding pk)
  (let loop ((ls *model-active-layers*))
    (if (null? ls)
        (make-binding 'nop)
        (let* ((L (car ls))
               (b (keymap-ref *model-keymap* L pk (make-binding 'trns))))
          (if (binding-trns? b)
              (loop (cdr ls))
              b)))))

;; Remember the resolved binding at press time.
;;
;; This models firmware behavior: release semantics are paired with the press
;; that created them, not with a fresh lookup.
(define (latch! pk uid binding)
  (set! *model-latch*
    (cons (cons pk (cons uid binding))
          (alist-delete pk *model-latch* equal?)))
  #t)

(define (unlatch! pk)
  (set! *model-latch* (alist-delete pk *model-latch* equal?))
  #t)

(define (lookup-latched pk)
  (let ((p (assoc pk *model-latch*)))
    (and p (cdr p))))

;; -----------------------------------------------------------------------------
;; helpers
;; -----------------------------------------------------------------------------
(define (binding-kc? b)
  (and (pair? b) (eq? (car b) 'kc) (pair? (cdr b)) (null? (cddr b))))

(define (binding-mo? b)
  (and (pair? b) (eq? (car b) 'mo) (pair? (cdr b)) (null? (cddr b))))

(define (binding-nop? b)
  (and (pair? b) (eq? (car b) 'nop) (null? (cdr b))))

(define (binding-trns? b)
  (and (pair? b) (eq? (car b) 'trns) (null? (cdr b))))

(define (binding-kc b) (cadr b))
(define (binding-layer b) (cadr b))

;; Allocate a new opaque uid symbol for a press interval.
(define (new-uid!)
  (let ((n *model-uid-counter*))
    (set! *model-uid-counter* (+ *model-uid-counter* 1))
    (string->symbol (string-append "U" (number->string n)))))
