(import (scheme base)
        (scheme cxr)
        (srfi 1)
        (tmc)
        (tmc chan)
        (tmc cli)
        (kbdx adapter)
        (kbdx choice)
        (kbdx event)
        (kbdx keymap)
        (prefix (kbdx model v0) gld:)
        (prefix (kbdx model v1) sut:)
        (kbdx tmc))

;; -----------------------------------------------------------------------------
;; Inner Binder Conformance, v0 Vocabulary
;; -----------------------------------------------------------------------------
;;
;; This check compares two Scheme binder models against the old v0 input and
;; binding vocabulary:
;;
;; - GLD is the frozen pre-extension model in `binder-v0.scm`.
;; - SUT is the active model in `binder-v1.scm`.
;;
;; At the commit that introduces this file both models are identical. That looks
;; boring, but it creates a useful compatibility oracle for future binder work:
;; once `binder-v1.scm` grows new behavior, this check keeps the old behavior
;; pinned. It should continue to pass as long as old key/layer semantics remain
;; a conservative subset of the active model.

;; Receive one event pair from golden/sut channels at a shared count.
(define (recv-pair count)
  (let ((g (RECV 'gld count))
        (s (RECV 'sut count)))
    (values g s)))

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
;;    fresh keys, never duplicating currently pressed keys, and emit one event.
;; 3. On the last transition, force a full release of all pressed keys.
(define (gen-task)
  (let* ((n-cap (active-finger-cap))
         (initial-count (choose-int 1 n-cap))
         (initial-downs (choose-distinct-keys initial-count BINDER_TEST_LAYOUT_PKS))
         (first-ev (make-frame 'in 0
                               (map (lambda (pk) (make-event 'down pk))
                                    initial-downs)))
         (rounds (generator-transition-limit)))
    (SEND 'gen first-ev)
    (let loop ((ts 1) (pressed initial-downs) (remaining rounds))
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
                 (ev (make-frame 'in ts
                                 (append
                                  (map (lambda (pk) (make-event 'up pk))
                                       to-release)
                                  (map (lambda (pk) (make-event 'down pk))
                                       to-press))))
                 (next-pressed (append to-press after-release)))
            (SEND 'gen ev)
            (loop (+ ts 1) next-pressed (- remaining 1)))))))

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
            (let ((egx (filter-actions evg 'bind 'down 'up 'add 'rem))
                  (esx (filter-actions evs 'bind 'down 'up 'add 'rem)))
              (ASSERT (= count-s count-g) "counts do not match")
              (ASSERT (= count-s (+ count 1)) "count unexpected")
              (ASSERT (equal? egx esx) "matcher: gld vs sut")
              (loop (+ count 1)))))))))

;; Broadcast input channel consumed by both model tasks.
(CHAN 'gen 'BCAST)
;; Broadcast output channel for golden model events.
(CHAN 'gld 'BCAST)
;; Broadcast output channel for SUT model events.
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
