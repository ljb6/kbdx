(import (scheme base)
        (scheme cxr)
        (scheme load)
        (srfi 1)
        (tmc)
        (tmc chan)
        (tmc cli)
        (kbdx event)
        (kbdx hid)
        (kbdx keymap)
        (kbdx model)
        (kbdx tmc))

;; -----------------------------------------------------------------------------
;; Generic Pipeline Utilities
;; -----------------------------------------------------------------------------

;; Keep only selected action kinds from an event while preserving timestamp/type.
(define (filter-actions ev . acts)
  (append (list (car ev) (cadr ev))
          (filter (lambda (act)
                    (memq (car act) acts))
                  (cddr ev))))

;; Receive one event pair from golden/sut channels at a shared count.
(define (recv-pair count)
  (let ((g (RECV 'gld count))
        (s (RECV 'sut count)))
    (values g s)))

;; -----------------------------------------------------------------------------
;; Conformance Test Specific Logic
;; -----------------------------------------------------------------------------

;; Upper bound for simultaneously pressed keys in generated inputs.
(define ABSOLUTE_MAX_ACTIVE_FINGERS 2)

;; Default number of mixed release/press iterations after the initial press event.
(define DEFAULT_GENERATOR_TRANSITIONS 2)

;; Parameter for number of mixed release/press iterations.
(define generator-transition-limit
  (make-parameter DEFAULT_GENERATOR_TRANSITIONS))

;; Parameter for desired max simultaneous fingers (capped by ABSOLUTE_MAX_ACTIVE_FINGERS).
(define generator-active-finger-limit
  (make-parameter ABSOLUTE_MAX_ACTIVE_FINGERS))

(define BINDER_TEST_LAYOUT_PKS '(0 2 3))

(define BINDER_TEST_LAYOUT_KCS
  '((0 . KC_A)
    (2 . KC_B)
    (3 . KC_C)))

(define (make-binder-test-keymap)
  (fold (lambda (entry km)
          (keymap-bind km 0 (car entry) (bind-kc (cdr entry))))
        (keymap-empty)
        BINDER_TEST_LAYOUT_KCS))

;; Pick one value nondeterministically from a non-empty options list.
(define (choose-one options)
  (ASSERT (not (null? options)) "choose-one: empty options")
  (apply CHOOSE options))

;; Pick an integer nondeterministically in the inclusive range [lo, hi].
(define (choose-int lo hi)
  (ASSERT (<= lo hi) "choose-int: invalid range")
  (apply CHOOSE (iota (+ 1 (- hi lo)) lo)))

;; Pick n distinct keys nondeterministically from a candidate key list.
(define (choose-distinct-keys n candidates)
  (ASSERT (<= n (length candidates)) "choose-distinct-keys: not enough candidates")
  (let loop ((k n) (pool candidates) (acc '()))
    (if (= k 0)
        (reverse acc)
        (let ((pk (choose-one pool)))
          (loop (- k 1) (delete pk pool) (cons pk acc))))))

;; Remove all keys in rem from xs.
(define (remove-keys xs rem)
  (fold (lambda (pk acc) (delete pk acc)) xs rem))

;; Build a synthetic input event from timestamp and up/down key sets.
(define (make-input-event t ups downs)
  (apply ev-in t
         (append (map act-pk-up ups)
                 (map act-pk-down downs))))

;; Compute effective active-finger cap for this run.
(define (active-finger-cap)
  (min ABSOLUTE_MAX_ACTIVE_FINGERS
       (generator-active-finger-limit)
       (length BINDER_TEST_LAYOUT_PKS)))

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
(define (sut-task)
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
           (CLOSE 'sut)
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
              (when (pair? out-actions)
                (let ((out (apply ev-out (ev-t ev) out-actions)))
                  (SEND 'sut out)))
              (loop (if (number? next) next cnt)))))))))

;; Golden reference task: run pure model for the same input stream.
(define (gld-task)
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
           (CLOSE 'gld)
           (STOP))
          (else
            (let* ((r (model-step! (list ev)))
                   (status (vector-ref r 0))
                   (outs (vector-ref r 1))
                   (msg (vector-ref r 2)))
              (cond
                ((eq? status 'ok)
                 (for-each (lambda (e) (SEND 'gld e)) outs)
                 (loop (if (number? next) next cnt)))
                (else
                  (error "model failure" status msg))))))))))

;; Input generator for this conformance scenario.
;; Algorithm:
;; 1) Emit one press-only input event with 1..N fresh keys.
;; 2) Repeat X times: release 0..K currently pressed keys, then press 0..(N-K)
;;    fresh keys (never duplicating currently pressed keys), and emit one event.
;; 3) On the last transition, force a full release (all currently pressed keys).
(define (gen-task)
  (let* ((n-cap (active-finger-cap))
         (initial-count (choose-int 1 n-cap))
         (initial-downs (choose-distinct-keys initial-count BINDER_TEST_LAYOUT_PKS))
         (first-ev (make-input-event 0 '() initial-downs))
         (rounds (generator-transition-limit)))
    (SEND 'gen first-ev)
    (let loop ((t 1) (pressed initial-downs) (remaining rounds))
      (if (= remaining 0)
          (begin
            (CLOSE 'gen)
            (STOP))
          (let* ((k (length pressed))
                 (last-transition? (= remaining 1))
                 (release-count (if last-transition?
                                    k
                                    (choose-int 0 k)))
                 (to-release (if last-transition?
                                 pressed
                                 (choose-distinct-keys release-count pressed)))
                 (after-release (remove-keys pressed to-release))
                 (available-downs (filter (lambda (pk)
                                            (and (not (memv pk after-release))
                                                 (not (memv pk to-release))))
                                          BINDER_TEST_LAYOUT_PKS))
                 (down-cap (min (- n-cap (length after-release))
                                (length available-downs)))
                 (press-count (if last-transition?
                                  0
                                  (choose-int 0 down-cap)))
                 (to-press (if (= press-count 0)
                               '()
                               (choose-distinct-keys press-count
                                                     available-downs)))
                 (ev (make-input-event t to-release to-press))
                 (next-pressed (append to-press after-release)))
            (SEND 'gen ev)
            (loop (+ t 1) next-pressed (- remaining 1)))))))

;; Pairwise matcher: compare normalized golden and sut outputs event-by-event.
(define (matcher-task)
  (let loop ((count 0))
    (let-values (((eg es) (recv-pair count)))
      (let ((count-s (cdr es))
            (count-g (cdr eg))
            (evs (car es))
            (evg (car eg)))
        (cond
          ((and (eq? evg 'CLOSED) (eq? evs 'CLOSED))
           (CLOSE 'done)
           (STOP))
          ((eq? evg 'EMPTY)
           (AWAIT 'gld)
           (loop count))
          ((eq? evs 'EMPTY)
           (AWAIT 'sut)
           (loop count))
          (else
            (ASSERT (and (not (eq? evg 'CLOSED))
                         (not (eq? evs 'CLOSED)))
                    "no chan should be closed")
            (let ((egx (filter-actions evg 'down 'up))
                  (esx (filter-actions evs 'down 'up)))
              (ASSERT (= count-s count-g) "counts do not match")
              (ASSERT (= count-s (+ count 1)) "count unexpected")
              (ASSERT (equal? egx esx) "matcher: gld vs sut")
              (loop (+ count 1)))))))))

;; Dylib path used to load generated chibi-c bindings for core symbols.
(define dylib
  #f)

(define (emit! ev) ev)

;; Broadcast input channel consumed by both sut and golden tasks.
(CHAN 'gen 'BCAST)
;; Broadcast output channel for golden model events.
(CHAN 'gld 'BCAST)
;; Broadcast output channel for SUT events.
(CHAN 'sut 'BCAST)
;; Completion channel used by matcher to signal finished comparison.
(CHAN 'done)
;; Spawn non-preemptible generator task.
(SPAWN (non-preemptible gen-task))
;; Spawn non-preemptible system-under-test task.
(SPAWN (non-preemptible sut-task))
;; Spawn non-preemptible golden model task.
(SPAWN (non-preemptible gld-task))
;; Spawn non-preemptible matcher task.
(SPAWN (non-preemptible matcher-task))
;; Conformance succeeds once matcher reports both streams fully matched.
(POSTCONDITION
  (eq? (RECV 'done) 'CLOSED))

;; CLI entrypoint: run full model-checker exploration for this harness.
(with-cli/rest rest
               (when (not (= (length rest) 1))
                 (error "usage: conformance-test.scm [tmc-options] -- <ffi-dylib>"))
               (set! dylib (car rest))
               (load dylib)
               (EXPLORE))
