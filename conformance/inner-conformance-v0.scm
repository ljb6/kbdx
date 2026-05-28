(import (scheme base)
        (scheme cxr)
        (srfi 1)
        (tmc)
        (tmc chan)
        (tmc cli)
        (kbdx checker stream)
        (kbdx checker choice)
        (kbdx event)
        (kbdx keymap)
        (prefix (kbdx model v0) gld:)
        (prefix (kbdx model v1) sut:)
        (kbdx tmc))

;; -----------------------------------------------------------------------------
;; Inner Binder Conformance, v0 Vocabulary
;; -----------------------------------------------------------------------------
;;
;; This check compares two Scheme binder models against the v0 frame and
;; binding vocabulary:
;;
;; - GLD is the frozen pre-extension model in `(kbdx model v0)`.
;; - SUT is the active model in `(kbdx model v1)`.
;;
;; At the commit that introduces this file both models are identical. That looks
;; boring, but it creates a useful compatibility oracle for future binder work:
;; once `v1.scm` grows new behavior, this check keeps the old behavior
;; pinned. It should continue to pass as long as old key/layer semantics remain
;; a conservative subset of the active model.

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

(define (make-binder-test-keymap make-binding)
  (fold (lambda (entry km)
          (keymap-bind km 0 (car entry) (make-binding 'kc (cdr entry))))
        (keymap-empty)
        BINDER_TEST_LAYOUT_KCS))

;; Compute effective active-finger cap for this run.
(define (active-finger-cap)
  (min ABSOLUTE_MAX_ACTIVE_FINGERS
       (generator-active-finger-limit)
       (length BINDER_TEST_LAYOUT_PKS)))

(define (model-task reset! step! make-binding out-chan)
  (let* ((model-km (make-binder-test-keymap make-binding)))
    (reset! model-km)
    (let loop ((cnt 0))
      (let* ((rec (RECV 'gen cnt))
             (frame (car rec))
             (next (cdr rec)))
        (cond
          ((eq? frame 'EMPTY)
           (AWAIT 'gen)
           (loop cnt))
          ((eq? frame 'CLOSED)
           (CLOSE out-chan)
           (STOP))
          (else
            (SEND out-chan (step! frame))
            (loop (if (number? next) next cnt))))))))

(define (sut-task)
  (model-task sut:model-reset! sut:model-step! sut:make-binding 'sut))

(define (gld-task)
  (model-task gld:model-reset! gld:model-step! gld:make-binding 'gld))

;; Input generator for this conformance scenario.
;; Algorithm:
;; 1. Emit one press-only input frame with 1..N fresh keys.
;; 2. Repeat X times: release 0..K currently pressed keys, then press 0..(N-K)
;;    fresh keys, never duplicating currently pressed keys, and emit one frame.
;; 3. On the last transition, force a full release of all pressed keys.
(define (gen-task)
  (let* ((n-cap (active-finger-cap))
         (initial-count (choose-int 1 n-cap))
         (initial-presses (choose-distinct-keys initial-count BINDER_TEST_LAYOUT_PKS))
         (first-frame (make-frame 'in 0
                                  (map (lambda (pk) (make-event 'press pk))
                                       initial-presses)))
         (rounds (generator-transition-limit)))
    (SEND 'gen first-frame)
    (let loop ((ts 1) (pressed initial-presses) (remaining rounds))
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
                                            BINDER_TEST_LAYOUT_PKS))
                 (press-cap (min (- n-cap (length after-release))
                                 (length available-presses)))
                 (press-count (if last-transition?
                                  0
                                  (choose-int 0 press-cap)))
                 (to-press (if (= press-count 0)
                               '()
                               (choose-distinct-keys press-count
                                                     available-presses)))
                 (frame (make-frame 'in ts
                                    (append
                                     (map (lambda (pk) (make-event 'release pk))
                                          to-release)
                                     (map (lambda (pk) (make-event 'press pk))
                                          to-press))))
                 (next-pressed (append to-press after-release)))
            (SEND 'gen frame)
            (loop (+ ts 1) next-pressed (- remaining 1)))))))

;; Pairwise matcher: compare normalized golden and sut output frames.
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
            (let ((egx (filter-events evg 'latch 'down 'up 'add 'rem))
                  (esx (filter-events evs 'latch 'down 'up 'add 'rem)))
              (ASSERT (= count-s count-g) "counts do not match")
              (ASSERT (= count-s (+ count 1)) "count unexpected")
              (ASSERT (equal? egx esx) "matcher: gld vs sut")
              (loop (+ count 1)))))))))

;; Broadcast input channel consumed by both model tasks.
(CHAN 'gen 'BCAST)
;; Broadcast output channel for golden model frames.
(CHAN 'gld 'BCAST)
;; Broadcast output channel for SUT model frames.
(CHAN 'sut 'BCAST)
;; Completion channel used by matcher to signal finished comparison.
(CHAN 'done)

(SPAWN (non-preemptible gen-task))
(SPAWN (non-preemptible sut-task))
(SPAWN (non-preemptible gld-task))
(SPAWN (non-preemptible matcher-task))

;; Conformance succeeds once matcher reports both streams fully matched.
(POSTCONDITION
  (eq? (RECV 'done) 'CLOSED))

;; CLI entrypoint: run full model-checker exploration for this compatibility check.
(with-cli
  (EXPLORE))
