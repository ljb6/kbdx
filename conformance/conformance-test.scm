(import (scheme base)
        (scheme cxr)
        (scheme load)
        (scheme write)
        (srfi 1)
        (tmc)
        (tmc chan)
        (tmc cli)
        (tmc core)
        (kbdx adapter ffi)
        (kbdx checker choice)
        (kbdx checker stream)
        (kbdx event)
        (kbdx hash)
        (kbdx hid)
        (kbdx keymap)
        (kbdx model)
        (kbdx tmc))

;; -----------------------------------------------------------------------------
;; Binder Conformance Coverage
;; -----------------------------------------------------------------------------
;;
;; This is a small executable specification comparing the C binder against the
;; Scheme binder model.
;;
;; 1. The generator creates one stream of physical input frames.
;; 2. TMC broadcasts that exact stream to two tasks:
;;    - `sut-task`, which drives the real C binder through FFI.
;;    - `gld-task`, which drives the Scheme model.
;; 3. The matcher compares their observable output frames in lockstep.
;;
;; The important discipline is that the generator is the only source of
;; nondeterminism. The SUT and the golden model (GLD) do not get to choose
;; anything; they only react. If their output differs, either the implementation
;; is wrong, the model is wrong, or this adapter has failed to observe both
;; sides through the same vocabulary.
;;
;; Every input frame carries a timestamp, and the C side receives that timestamp
;; through test_set_millis before binder_update runs.
;;
;; Time is intentionally modeled as the firmware clock: a millisecond counter
;; whose observable value is in [0, 65536). The C binder computes elapsed time
;; with uint16_t subtraction, and the Scheme model mirrors that with
;; modulo-65536 arithmetic.
;;
;; The generator does not enumerate every possible millisecond. Instead it
;; advances time through a tiny abstract domain:
;;
;; - +1 ms: ordinary adjacent scans.
;; - +128 ms: a larger but still small clock jump.
;; - +65535 ms: one millisecond backwards modulo 65536, which forces wraparound
;;   cases without enumerating the whole clock domain.
;;
;; The test layout mirrors the synthetic C keymap for the keys that this check
;; explores. At v0 this check intentionally stays within ordinary key bindings.
;;
;; The generator below is not a list of expected-output unit tests. It produces
;; bounded physical input traces nondeterministically: mixed press/release
;; histories, single-key traces with abstract-time empty input frames, two-key
;; traces, and an explicit buffer-pressure trace. Once those traces flow through
;; the SUT and the model, they crystallize into at least these semantic cases:
;;
;; - bounded ordinary press/release histories.
;; - same-frame multi-key presses and releases.
;; - explicit empty output frames when no key intent is emitted.
;; - small explicit SUT ring buffers reach their usable-capacity boundary.
;;
;; The Scheme model emits a richer stream than the C binder adapter does. In
;; particular, the model emits internal `(latch ...)` events so other validators
;; can reason about press intervals and latching. The C binder does not expose
;; those internal facts as intents, so this C-vs-model matcher intentionally
;; discards them.
;;
;; What remains is the observable contract at the binder boundary:
;; - `(down KC_X)` / `(up KC_X)` for key intents
;; - `(mod-down bits)` / `(mod-up bits)` for modifier intents
;; - `(action down name arg)` / `(action up name arg)` for action intents
;;
;; `(add layer)` / `(rem layer)` trace events are also excluded here because the
;; C binder performs internal layer changes directly instead of emitting them
;; through the intent ring buffer.

;; -----------------------------------------------------------------------------
;; Conformance Test Specific Logic
;; -----------------------------------------------------------------------------

;; Upper bound for simultaneously pressed keys in the mixed generator.
(define ABSOLUTE_MAX_ACTIVE_FINGERS 3)

;; Firmware ring-buffer capacity used by the SUT adapter.
(define DEFAULT_RBUF_CAP 128)

;; Default number of mixed release/press iterations after the initial press event.
(define DEFAULT_GENERATOR_TRANSITIONS 2)

;; Abstract clock increments explored by generated traces.
(define CLOCK-MODULUS 65536)
(define DEFAULT_CLOCK-STEPS '(1 128 65535))
(define BOUNDARY_CLOCK-STEPS '(1 99 100 101 119 120 121 199 200 201 349 350 351 65535))
(define GENERATOR-SHAPES
  '(mixed single-key two-key one-output buffer-pressure white-interrupt same-color
    different-color same-frame-different-color release-before-press layer-before-lookup rolling-interrupt same-tick-hold timeout repress wraparound))

;; Parameter for number of mixed release/press iterations.
(define generator-transition-limit
  (make-parameter DEFAULT_GENERATOR_TRANSITIONS))

;; Parameter for desired max simultaneous fingers (capped by ABSOLUTE_MAX_ACTIVE_FINGERS).
(define generator-active-finger-limit
  (make-parameter ABSOLUTE_MAX_ACTIVE_FINGERS))

;; Parameters for the SUT adapter's ring-buffer capacities.
(define sut-edge-rbuf-cap
  (make-parameter DEFAULT_RBUF_CAP))

(define sut-intent-rbuf-cap
  (make-parameter DEFAULT_RBUF_CAP))

;; Parameter for abstract clock increments explored by generated traces.
(define clock-steps
  (make-parameter DEFAULT_CLOCK-STEPS))

;; Parameter for restricting generator shape during coverage experiments.
(define generator-shapes
  (make-parameter GENERATOR-SHAPES))

;; Parameters for experimental sampled DFS over CHOOSE options. When enabled,
;; TMC still explores systematically, but each CHOOSE point is reduced to a
;; deterministic seed-dependent subset of the available option indices.
(define choice-sample-limit
  (make-parameter #f))

(define choice-sample-seed
  (make-parameter 0))

(define choice-sample-start-clock
  (make-parameter 1))

;; Experimental subtree-skip samplers. Unlike `choice-sample-limit`, these do
;; not shrink the recorded option domain. They let TMC propose its DFS index,
;; then sometimes jump to a higher index, thereby skipping the lower siblings'
;; subtrees for that execution.
(define choice-random-mode
  (make-parameter 'none))

(define choice-random-influences
  (make-parameter 1))

(define current-execution-count
  (make-parameter 0))

(define max-history-length
  (make-parameter 0))

(define random-influences-left
  (make-parameter 0))

(define BINDER_TEST_LAYOUT_BINDINGS
  (list (cons 0 (make-binding 'kc 'KC_A))
        (cons 2 (make-binding 'kc 'KC_B))
        (cons 3 (make-binding 'kc 'KC_C))
        ;; Keep this isomorphic to core/keymap.c's conformance fixture.
        (cons 4 (make-binding 'th 2 (make-binding 'kc 'KC_D) (make-binding 'mod 1) 200))
        (cons 5 (make-binding 'th 3 (make-binding 'action 'test_action 17) (make-binding 'kc 'KC_E) 200))
        (cons 6 (make-binding 'th 2 (make-binding 'kc 'KC_F) (make-binding 'action 'test_action 23) 200))
        (cons 7 (make-binding 'th 4 (make-binding 'kc 'KC_G) (make-binding 'mo 1) 200))
        (cons 8 (make-binding 'th 3 (make-binding 'kc 'KC_I) (make-binding 'kc 'KC_J) 350))
        (cons 9 (make-binding 'th 5 (make-binding 'td) (make-binding 'kc 'KC_H) 200))))

(define BINDER_TEST_KEY_COLORS '((2 . 1)))
(define BINDER_TEST_INTERRUPTION_RULES
  '((tap even even) (hold even odd)
    (hold odd even) (tap odd odd)))

(define BINDER_TEST_LAYER1_BINDINGS
  (list (cons 4 (make-binding 'kc 'KC_F5))))

(define BINDER_TEST_LAYOUT_PKS
  (map car BINDER_TEST_LAYOUT_BINDINGS))

;; Keep the exhaustive mixed cross-product small. TAP-HOLD behavior is covered
;; by the focused replayable families below, while this retains its original
;; ordinary-binding stress role.
(define MIXED_LAYOUT_PKS '(0 2 3))

(define ACTION-NAME-HASHES
  (list (cons (fnv1a32 "test_action") 'test_action)))

(define (action-name-from-hash h)
  (let ((p (assoc h ACTION-NAME-HASHES)))
    (and p (cdr p))))

(define (make-binder-test-keymap)
  (let ((base-km
         (fold (lambda (entry km)
                 (keymap-bind km 0 (car entry) (cdr entry)))
               (keymap-empty)
               BINDER_TEST_LAYOUT_BINDINGS)))
    (fold (lambda (entry km)
            (keymap-bind km 1 (car entry) (cdr entry)))
          base-km
          BINDER_TEST_LAYER1_BINDINGS)))

(define (choose-clock-step)
  (choose-one (clock-steps)))

(define (advance-time ts)
  (modulo (+ ts (choose-clock-step)) CLOCK-MODULUS))

(define (shape-valid? shape)
  (memq shape GENERATOR-SHAPES))

(define (parse-shape opt s)
  (let ((shape (string->symbol s)))
    (cond
      ((eq? shape 'all) GENERATOR-SHAPES)
      ((shape-valid? shape) (list shape))
      (else (error opt "expects a known conformance shape")))))

(define (parse-clock-profile opt s)
  (let ((profile (string->symbol s)))
    (case profile
      ((default) DEFAULT_CLOCK-STEPS)
      ((boundary) BOUNDARY_CLOCK-STEPS)
      (else (error opt "expects default or boundary")))))

(define (parse-random-mode opt s)
  (let ((mode (string->symbol s)))
    (case mode
      ((none pure pct pct-power) mode)
      (else (error opt "expects none, pure, pct, or pct-power")))))

(define (mix32 x)
  (let* ((m 4294967296)
         (x (modulo (+ x 2654435761) m))
         (x (modulo (* x 2246822519) m))
         (x (modulo (+ x 3266489917) m)))
    x))

(define (hash-unit seed exec clk salt)
  (/ (mix32 (+ seed (* 1000003 exec) (* 9176 clk) salt))
     4294967296))

(define (hash-int seed exec clk salt n)
  (modulo (mix32 (+ seed (* 1000003 exec) (* 9176 clk) salt)) n))

(define (dedupe-ints xs)
  (let loop ((rest xs) (seen '()) (out '()))
    (cond
      ((null? rest) (reverse out))
      ((memv (car rest) seen) (loop (cdr rest) seen out))
      (else (loop (cdr rest) (cons (car rest) seen) (cons (car rest) out))))))

(define (take-ints n xs)
  (if (or (= n 0) (null? xs))
      '()
      (cons (car xs) (take-ints (- n 1) (cdr xs)))))

(define (sampled-indices clk options)
  (let* ((n (length options))
         (limit (choice-sample-limit))
         (seed (choice-sample-seed)))
    (if (or (not limit)
            (< clk (choice-sample-start-clock))
            (>= limit n))
        (iota n)
        (let* ((candidates
                (map (lambda (i)
                       (modulo (mix32 (+ seed (* 131 clk) (* 17 i))) n))
                     (iota (* 3 n))))
               ;; Keep branch 0 so the first execution remains the ordinary DFS
               ;; path; fill the rest from the deterministic shuffled stream.
               (unique (dedupe-ints (cons 0 candidates))))
          (take-ints limit unique)))))

(define (index-of-int x xs)
  (let loop ((rest xs) (i 0))
    (cond
      ((null? rest) #f)
      ((= x (car rest)) i)
      (else (loop (cdr rest) (+ i 1))))))

(define (sampled-option-select clk options)
  (let ((idx (select/dfs)))
    (if (or (eq? idx 'STOP) (eq? idx 'PRUNE))
        idx
        (list-ref (sampled-indices clk options) idx))))

(define (sampled-option-record clk idx options)
  (when (integer? idx)
    (let* ((indices (sampled-indices clk options))
           (virtual-idx (index-of-int idx indices)))
      (ASSERT virtual-idx "sampled-option-record: index not in sample")
      (add-history virtual-idx (- (length indices) 1)))))

(define (run-with-choice-sampling thunk)
  (if (choice-sample-limit)
      (parameterize ((*option-select-hooks* (list sampled-option-select))
                     (*option-record-hooks* (list sampled-option-record)))
        (thunk))
      (thunk)))

(define (random-sampler-enabled?)
  (not (eq? (choice-random-mode) 'none)))

(define (random-exec-start-hook exec-count)
  (current-execution-count exec-count)
  (random-influences-left (choice-random-influences)))

(define (random-exec-end-hook hist status)
  (max-history-length (max (max-history-length) (length hist))))

(define (remaining-decisions clk)
  (max 1 (- (max-history-length) clk)))

(define (random-influence-probability clk)
  (let ((mode (choice-random-mode))
        (d (choice-random-influences))
        (left (random-influences-left))
        (remaining (remaining-decisions clk)))
    (case mode
      ((pure)
       (if (= (max-history-length) 0)
           0
           (min 1 (/ d (max-history-length)))))
      ((pct)
       (min 1 (/ left remaining)))
      ((pct-power)
       ;; User-suggested bias curve: as we approach the end of the trace, the
       ;; chance of influencing the current choice rises with 1/remaining^d.
       (min 1 (/ d (expt remaining d))))
      (else 0))))

(define (random-option-select clk options)
  (let* ((dfs-idx (select/dfs))
         (n (length options))
         (exec (current-execution-count)))
    (cond
      ((or (eq? dfs-idx 'STOP) (eq? dfs-idx 'PRUNE)) dfs-idx)
      ((>= dfs-idx n) 0)
      ((or (= exec 1)
           (<= (max-history-length) 0)
           (>= dfs-idx (- n 1))
           (<= (random-influences-left) 0))
       dfs-idx)
      (else
        (let ((p (random-influence-probability clk))
              (u (hash-unit (choice-sample-seed) exec clk 271828)))
          (if (> u p)
              dfs-idx
              (let* ((span (- n dfs-idx 1))
                     (jump (hash-int (choice-sample-seed) exec clk 314159 span))
                     (idx (+ dfs-idx 1 jump)))
                (random-influences-left (- (random-influences-left) 1))
                ;; The replay suffix belongs to the old DFS subtree. Once we
                ;; jump to a higher sibling, the remaining choices must be
                ;; selected under the new prefix.
                (set-replay! '())
                idx)))))))

(define (run-with-random-sampling thunk)
  (if (random-sampler-enabled?)
      (parameterize ((*option-select-hooks* (list random-option-select))
                     (*exec-start-hooks*
                      (cons random-exec-start-hook (*exec-start-hooks*)))
                     (*exec-end-hooks*
                      (cons random-exec-end-hook (*exec-end-hooks*))))
        (thunk))
      (thunk)))

(define (run-with-samplers thunk)
  (run-with-random-sampling
    (lambda ()
      (run-with-choice-sampling thunk))))

;; Compute effective active-finger cap for this run.
(define (active-finger-cap)
  (min ABSOLUTE_MAX_ACTIVE_FINGERS
       (generator-active-finger-limit)
       (length BINDER_TEST_LAYOUT_PKS)))

;; Convert one C intent into the frame event vocabulary.
;;
;; This is the SUT observation boundary. The C binder speaks in compact firmware
;; structs; the matcher speaks in Scheme frame event terms. Keeping the translation
;; here small and explicit makes it harder to accidentally compare apples to
;; oranges.
;;
;; `INTENT_KIND_KEY` carries a HID keycode. We translate the numeric code back
;; into its `KC_*` symbol so the output looks exactly like the model output.
;;
;; `INTENT_KIND_ACTION` carries the action function identity and a compact
;; argument payload. For conformance we do not execute that action. Executing it
;; would drag keyboard-specific effects into this generic binder check. Instead
;; we observe the action intent itself as `(action down name arg)` or
;; `(action up name arg)`. Stateful action behavior can then be modeled in a
;; separate layer by consuming this event stream.
;;
;; The C binding keeps the human-readable action name in the intent. The FFI
;; bridge observes that name through a stable FNV-1a hash and maps known hashes
;; back to Scheme symbols. This keeps the event vocabulary readable while
;; avoiding dependence on raw function pointers or keyboard-specific execution.
(define (edge-rbuf-push-byte edges byte)
  (let ((edge (edge-make)))
    (ASSERT edge "edge-make failed")
    (edge-v! edge byte)
    (let ((ok (edge_rbuf_push edges edge)))
      (edge-destroy edge)
      ok)))

;; System-under-test task.
;;
;; This task is the "real firmware" side of the comparison. It owns real C
;; objects allocated through FFI:
;;
;; - `bnd` is the real `struct binder`.
;; - `edges` is the firmware input ring buffer of physical key edge events.
;; - `ints` is the firmware output ring buffer of binder intents.
;; - `intent` is a scratch object used while draining `ints`.
;;
;; For each generated frame we perform the same three steps the firmware would:
;;
;; 1. Set the fake test clock to the frame timestamp.
;; 2. Encode every physical `(press pk)` / `(release pk)` edge as a packed
;;    edge byte.
;; 3. Call `binder_update` and translate produced intents back into frame
;;    events.
;;
;; Empty `(in ts)` frames are deliberately meaningful here. They do not enqueue a
;; physical key transition, but they still set the clock and call
;; `binder_update`, so both sides must explicitly agree that nothing was emitted.
(define (sut-task)
  (let* ((bnd (binder_make))
         (edges (edge_rbuf_make (sut-edge-rbuf-cap)))
         (ints (intent_rbuf_make (sut-intent-rbuf-cap)))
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
                              action-name-from-hash)))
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
           (CLOSE 'sut)
           (STOP))
          (else
            (test_set_millis (frame-ts frame))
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
                (SEND 'sut out))
              (loop (if (number? next) next cnt)))))))))

;; Golden reference task.
;;
;; This task is intentionally boring: it receives the same generated input frame
;; as the SUT and asks the pure Scheme model for the next output frame. The only
;; normalization it performs is `send-observable-intents`, which strips model
;; trace events before the matcher sees them. If the model emits no observable
;; intents, it still sends an empty `(out ts)` frame.
;;
;; If the model itself rejects an input, that is a model specification error for
;; this conformance check. Otherwise, its observable output frame is treated as
;; the reference behavior for the C binder.
(define (gld-task)
  (let* ((model-km (make-binder-test-keymap)))
    (model-reset! model-km BINDER_TEST_KEY_COLORS BINDER_TEST_INTERRUPTION_RULES)
    (let loop ((cnt 0))
      (let* ((rec (RECV 'gen cnt))
             (frame (car rec))
             (next (cdr rec)))
        (cond
          ((eq? frame 'EMPTY)
           (AWAIT 'gen)
           (loop cnt))
          ((eq? frame 'CLOSED)
           (CLOSE 'gld)
           (STOP))
          (else
            (send-observable-intents 'gld (model-step! frame))
            (loop (if (number? next) next cnt))))))))

;; Mixed input generator.
;;
;; This generator is intentionally small but nondeterministic. It explores short
;; histories with at most two simultaneously pressed keys. That cap is important:
;; TMC explores all choices, so adding one more simultaneous key can multiply the
;; state space very quickly.
;;
;; Algorithm:
;; 1) Emit one press-only input frame with 1..N fresh keys.
;; 2) Repeat X times: release 0..K currently pressed keys, then press 0..(N-K)
;;    fresh keys (never duplicating currently pressed keys), and emit one frame.
;; 3) On the last transition, force a full release (all currently pressed keys).
(define (send-frames-and-stop frames)
  (for-each (lambda (frame) (SEND 'gen frame)) frames)
  (CLOSE 'gen)
  (STOP))

(define (gen-mixed-task)
  (let* ((n-cap (min (active-finger-cap) (length MIXED_LAYOUT_PKS)))
         (initial-count (choose-int 1 n-cap))
         (initial-presses (choose-distinct-keys initial-count MIXED_LAYOUT_PKS))
         (first-frame (make-frame 'in 0
                                  (map (lambda (pk) (make-event 'press pk))
                                       initial-presses)))
         (rounds (generator-transition-limit)))
    (SEND 'gen first-frame)
    (let loop ((ts 0) (pressed initial-presses) (remaining rounds))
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
                 (available-presses (filter (lambda (pk)
                                              (and (not (memv pk after-release))
                                                   (not (memv pk to-release))))
                                            MIXED_LAYOUT_PKS))
                 (press-cap (min (- n-cap (length after-release))
                                 (length available-presses)))
                 (press-count (if last-transition?
                                  0
                                  (choose-int 0 press-cap)))
                 (to-press (if (= press-count 0)
                               '()
                               (choose-distinct-keys press-count
                                                     available-presses)))
                 (next-ts (advance-time ts))
                 (frame (make-frame 'in next-ts
                                    (append
                                     (map (lambda (pk) (make-event 'release pk))
                                          to-release)
                                     (map (lambda (pk) (make-event 'press pk))
                                          to-press))))
                 (next-pressed (append to-press after-release)))
            (SEND 'gen frame)
            (loop next-ts next-pressed (- remaining 1)))))))

;; Focused physical trace families.
;;
;; These generators still operate in the input vocabulary: physical key
;; transitions and empty input frames. They do not encode the expected answer.
;; The semantic names in the file header are what we, as readers, recognize
;; after the generated trace is interpreted by both binders.
(define (gen-single-key-task)
  (let* ((pk (choose-one BINDER_TEST_LAYOUT_PKS))
         (scan-ts (advance-time 0))
         (release-ts (advance-time scan-ts)))
    (send-frames-and-stop
      (list (make-frame 'in 0 (list (make-event 'press pk)))
            (make-frame 'in scan-ts '())
            (make-frame 'in release-ts (list (make-event 'release pk)))))))

(define (gen-two-key-task)
  (let* ((first (choose-one MIXED_LAYOUT_PKS))
         (second (choose-one (delete first MIXED_LAYOUT_PKS)))
         (second-ts (advance-time 0))
         (release-ts (advance-time second-ts)))
    (send-frames-and-stop
      (list (make-frame 'in 0 (list (make-event 'press first)))
            (make-frame 'in second-ts (list (make-event 'press second)))
            (make-frame 'in release-ts
                        (list (make-event 'release second)
                              (make-event 'release first)))))))

(define (gen-layer-probe-task)
  (let* ((hold-ts (advance-time 0))
         (probe-press-ts (advance-time hold-ts))
         (probe-release-ts (advance-time probe-press-ts))
         (hold-release-ts (advance-time probe-release-ts))
         (base-probe-press-ts (advance-time hold-release-ts))
         (base-probe-release-ts (advance-time base-probe-press-ts)))
    (send-frames-and-stop
      (list (make-frame 'in 0 (list (make-event 'press 7)))
            (make-frame 'in hold-ts '())
            (make-frame 'in probe-press-ts (list (make-event 'press 0)))
            (make-frame 'in probe-release-ts (list (make-event 'release 0)))
            (make-frame 'in hold-release-ts (list (make-event 'release 7)))
            (make-frame 'in base-probe-press-ts (list (make-event 'press 0)))
            (make-frame 'in base-probe-release-ts (list (make-event 'release 0)))))))

(define (gen-one-output-task)
  (send-frames-and-stop
    (list (make-frame 'in 0 (list (make-event 'press 0)))
          (make-frame 'in 1 (list (make-event 'release 0))))))

(define (gen-buffer-pressure-task)
  (let ((keys '(0 2 3)))
    (send-frames-and-stop
      (list (make-frame 'in 0
                        (map (lambda (pk) (make-event 'press pk)) keys))
            (make-frame 'in 1
                        (map (lambda (pk) (make-event 'release pk)) keys))))))

;; Timing-focused families are deliberately finite and replayable.  The mixed
;; generator remains useful stress coverage; these pin the TAP-HOLD boundaries.
(define (gen-white-interrupt-task)
  (let ((th (choose-one '(4 5 6 7))))
    (send-frames-and-stop (list (make-frame 'in 0 (list (make-event 'press th)))
      (make-frame 'in 1 (list (make-event 'press 0)))
      (make-frame 'in 2 (list (make-event 'release 0) (make-event 'release th)))))))
(define (gen-same-color-task)
  (let ((t (choose-one '(119 120 121))))
    (send-frames-and-stop (list (make-frame 'in 0 (list (make-event 'press 4)))
      (make-frame 'in 1 (list (make-event 'press 6)))
      (make-frame 'in t '()) (make-frame 'in (+ t 1) (list (make-event 'release 6) (make-event 'release 4)))))))
(define (gen-different-color-task)
  (send-frames-and-stop (list (make-frame 'in 0 (list (make-event 'press 4)))
    (make-frame 'in 1 (list (make-event 'press 5)))
    (make-frame 'in 2 (list (make-event 'release 5)))
    (make-frame 'in 3 (list (make-event 'release 4))))))
(define (gen-same-frame-different-color-task)
  ;; Neither TAP-HOLD was pending before this chord frame, so the two-pass
  ;; resolution deliberately leaves both pending.
  (send-frames-and-stop (list
    (make-frame 'in 0 (list (make-event 'press 4) (make-event 'press 5)))
    (make-frame 'in 1 (list (make-event 'release 5)))
    (make-frame 'in 2 (list (make-event 'release 4))))))
(define (gen-release-before-press-task)
  ;; The press is deliberately first in matrix order, but the prior TAP-HOLD
  ;; release is processed first and therefore remains a tap.
  (send-frames-and-stop (list
    (make-frame 'in 0 (list (make-event 'press 4)))
    (make-frame 'in 1 (list (make-event 'press 2) (make-event 'release 4)))
    (make-frame 'in 2 (list (make-event 'release 2))))))
(define (gen-layer-before-lookup-task)
  ;; Key 7 holds layer 1; after its frame hold pass, key 4 must be looked up
  ;; as layer 1's F5 rather than as layer 0's TAP-HOLD.
  (send-frames-and-stop (list (make-frame 'in 0 (list (make-event 'press 7)))
    (make-frame 'in 1 (list (make-event 'press 4)))
    (make-frame 'in 2 (list (make-event 'release 4)))
    (make-frame 'in 3 (list (make-event 'release 7))))))
(define (gen-rolling-interrupt-task)
  ;; A right-hand ordinary key that was pressed before a left TAP-HOLD must not
  ;; resolve that later TAP-HOLD.  Only later presses may resolve pending keys.
  (send-frames-and-stop
    (list (make-frame 'in 0 (list (make-event 'press 2)))
          (make-frame 'in 1 (list (make-event 'press 4)))
          (make-frame 'in 2 (list (make-event 'release 2)))
          (make-frame 'in 3 (list (make-event 'press 0)))
          (make-frame 'in 4 (list (make-event 'release 0)
                                  (make-event 'release 4))))))
(define (gen-same-tick-hold-task)
  (send-frames-and-stop
    (list (make-frame 'in 0 (list (make-event 'press 4)
                                  (make-event 'press 2)))
          (make-frame 'in 1 (list (make-event 'release 2)
                                  (make-event 'release 4))))))
(define (gen-timeout-task)
  (let ((t (choose-one '(199 200 201 349 350 351))))
    (send-frames-and-stop (list (make-frame 'in 0 (list (make-event 'press 8)))
      (make-frame 'in t '()) (make-frame 'in (+ t 1) (list (make-event 'release 8)))))))
(define (gen-repress-task)
  (let ((d (choose-one '(99 100 101))))
    (send-frames-and-stop (list (make-frame 'in 0 (list (make-event 'press 6)))
      (make-frame 'in 1 (list (make-event 'release 6)))
      (make-frame 'in (+ 1 d) (list (make-event 'press 6)))
      (make-frame 'in (+ 2 d) (list (make-event 'release 6)))))))
(define (gen-wraparound-task)
  (send-frames-and-stop (list (make-frame 'in 65500 (list (make-event 'press 4)))
    (make-frame 'in 84 '()) (make-frame 'in 85 (list (make-event 'release 4))))))

(define (gen-task)
  (let ((shape (apply CHOOSE (generator-shapes))))
    (case shape
      ((mixed) (gen-mixed-task))
      ((single-key) (gen-single-key-task))
      ((two-key) (gen-two-key-task))
      ((one-output) (gen-one-output-task))
      ((buffer-pressure) (gen-buffer-pressure-task))
      ((white-interrupt) (gen-white-interrupt-task))
      ((same-color) (gen-same-color-task))
      ((different-color) (gen-different-color-task))
      ((same-frame-different-color) (gen-same-frame-different-color-task))
      ((release-before-press) (gen-release-before-press-task))
      ((layer-before-lookup) (gen-layer-before-lookup-task))
      ((rolling-interrupt) (gen-rolling-interrupt-task))
      ((same-tick-hold) (gen-same-tick-hold-task))
      ((timeout) (gen-timeout-task))
      ((repress) (gen-repress-task))
      ((wraparound) (gen-wraparound-task))
      (else (send-frames-and-stop (list (make-frame 'in 0 '())))))))

;; Pairwise matcher.
;;
;; Both output channels are dense: every input frame produces one output frame.
;; Empty output is explicit as `(out ts)`. The matcher therefore compares the two
;; output frames at the same channel count:
;;
;; - the channel counts, so one side cannot skip or invent a frame
;; - the normalized frame payloads, so key/action ordering must agree
;;
;; This is stronger than "the final state is the same". A wrong intermediate
;; press/release ordering matters for HID and for stateful actions, even if a
;; later release happens to leave the final state looking harmless.
(define (matcher-task)
  (let loop ((count 0))
    (let-values (((eg es) (recv-pair 'gld 'sut count)))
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
            (let ((egx (observable-intents evg))
                  (esx (observable-intents evs)))
              (ASSERT (= count-s count-g) "counts do not match")
              (ASSERT (= count-s (+ count 1)) "count unexpected")
              (ASSERT (equal? egx esx) "matcher: gld vs sut")
              (loop (+ count 1)))))))))

;; Dylib path used to load generated chibi-c bindings for core symbols.
(define dylib
  #f)

(define (emit! frame) frame)

;; Broadcast input channel consumed by both sut and golden tasks.
(CHAN 'gen 'BCAST)
;; Broadcast output channel for golden model frames.
(CHAN 'gld 'BCAST)
;; Broadcast output channel for SUT frames.
(CHAN 'sut 'BCAST)
;; Completion channel used by matcher to signal finished comparison.
(CHAN 'done)
;; Start non-preemptible tasks.
(START-TASK gen-task)
(START-TASK sut-task)
(START-TASK gld-task)
(START-TASK matcher-task)
;; Conformance succeeds once matcher reports both streams fully matched.
(POSTCONDITION
  (eq? (RECV 'done) 'CLOSED))

;; Parse binder-specific options that come after the TMC `--` delimiter.
(define (usage)
  (error "usage: conformance-test.scm [tmc-options] -- <ffi-dylib> [--transitions N] [--fingers N] [--shape SHAPE] [--clock-profile PROFILE] [--rbuf-cap N] [--edge-rbuf-cap N] [--intent-rbuf-cap N] [--choice-sample N] [--sample-seed N] [--choice-sample-start-clock N] [--choice-random MODE] [--choice-influences N]"))

(define (parse-nonnegative-int opt s)
  (let ((n (string->number s)))
    (if (and (integer? n) (>= n 0))
        n
        (error opt "expects a non-negative integer, got" s))))

(define (parse-positive-int opt s)
  (let ((n (string->number s)))
    (if (and (integer? n) (> n 0))
        n
        (error opt "expects a positive integer, got" s))))

(define (power-of-two? n)
  (let loop ((x n))
    (cond
      ((= x 1) #t)
      ((odd? x) #f)
      (else (loop (quotient x 2))))))

(define (parse-rbuf-cap opt s)
  (let ((n (parse-positive-int opt s)))
    (if (and (<= 2 n 255) (power-of-two? n))
        n
        (error opt "expects a power-of-two capacity in [2, 255], got" s))))

(define (parse-binder-options! args)
  (when (null? args)
    (usage))
  (let loop ((rest (cdr args)))
    (cond
      ((null? rest) (car args))
      ((string=? (car rest) "--transitions")
       (when (null? (cdr rest))
         (usage))
       (generator-transition-limit
        (parse-nonnegative-int "--transitions" (cadr rest)))
       (loop (cddr rest)))
      ((or (string=? (car rest) "--fingers")
           (string=? (car rest) "--active-fingers"))
       (when (null? (cdr rest))
         (usage))
       (let ((n (parse-positive-int "--fingers" (cadr rest))))
         (when (> n ABSOLUTE_MAX_ACTIVE_FINGERS)
           (error "--fingers exceeds current hard cap" ABSOLUTE_MAX_ACTIVE_FINGERS))
         (generator-active-finger-limit n))
       (loop (cddr rest)))
      ((string=? (car rest) "--shape")
       (when (null? (cdr rest))
         (usage))
       (generator-shapes (parse-shape "--shape" (cadr rest)))
       (loop (cddr rest)))
      ((string=? (car rest) "--clock-profile")
       (when (null? (cdr rest))
         (usage))
       (clock-steps (parse-clock-profile "--clock-profile" (cadr rest)))
       (loop (cddr rest)))
      ((string=? (car rest) "--rbuf-cap")
       (when (null? (cdr rest))
         (usage))
       (let ((cap (parse-rbuf-cap "--rbuf-cap" (cadr rest))))
         (sut-edge-rbuf-cap cap)
         (sut-intent-rbuf-cap cap))
       (loop (cddr rest)))
      ((string=? (car rest) "--edge-rbuf-cap")
       (when (null? (cdr rest))
         (usage))
       (sut-edge-rbuf-cap (parse-rbuf-cap "--edge-rbuf-cap" (cadr rest)))
       (loop (cddr rest)))
      ((string=? (car rest) "--intent-rbuf-cap")
       (when (null? (cdr rest))
         (usage))
       (sut-intent-rbuf-cap (parse-rbuf-cap "--intent-rbuf-cap" (cadr rest)))
       (loop (cddr rest)))
      ((string=? (car rest) "--choice-sample")
       (when (null? (cdr rest))
         (usage))
       (choice-sample-limit
        (parse-positive-int "--choice-sample" (cadr rest)))
       (loop (cddr rest)))
      ((string=? (car rest) "--sample-seed")
       (when (null? (cdr rest))
         (usage))
       (choice-sample-seed
        (parse-nonnegative-int "--sample-seed" (cadr rest)))
       (loop (cddr rest)))
      ((string=? (car rest) "--choice-sample-start-clock")
       (when (null? (cdr rest))
         (usage))
       (choice-sample-start-clock
        (parse-nonnegative-int "--choice-sample-start-clock" (cadr rest)))
       (loop (cddr rest)))
      ((string=? (car rest) "--choice-random")
       (when (null? (cdr rest))
         (usage))
       (choice-random-mode (parse-random-mode "--choice-random" (cadr rest)))
       (loop (cddr rest)))
      ((string=? (car rest) "--choice-influences")
       (when (null? (cdr rest))
         (usage))
       (choice-random-influences
        (parse-positive-int "--choice-influences" (cadr rest)))
       (loop (cddr rest)))
      (else
       (usage)))))

;; CLI entrypoint: run bounded model-checker exploration for this conformance check.
(with-cli/rest rest
               (set! dylib (parse-binder-options! rest))
               (load dylib)
               (run-with-samplers
                 (lambda ()
                   (EXPLORE)
                   (write *last-explore-report*)
                   (newline))))
