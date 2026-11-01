;; Frame/event vocabulary shared by the model, validators, and SUT adapter.
;;
;; Frames contain events.
;;
;; An input frame contains edge events, or edges for short. Edges mark the press
;; and release of physical keys (`pk`). The scanner reports one input frame
;; after each scan phase, containing all physical key edges observed during that
;; phase:
;;
;;   (in  ts event ...)
;;   (press pk)
;;   (release pk)
;;
;; An output frame contains intent events and model trace events. Intent events,
;; or intents for short, mark the effect intended by physical key edges. Model
;; trace events expose internal model state changes used by conformance
;; checking; they are not firmware output. The binder/model emits output frames
;; at the same boundary:
;;
;;   (out ts event ...)
;;   (down kc)
;;   (up kc)
;;   (mod-down bitmask)
;;   (mod-up bitmask)
;;   (action down name arg)
;;   (action up name arg)
;;   (latch pk uid)
;;   (add layer)
;;   (rem layer)
;;
;; The frame timestamp is the scanner/binder boundary time. An empty input frame
;; `(in ts)` is a scan with no physical transitions; it is still meaningful
;; because time-dependent behavior such as tap-hold timeouts can fire.
;;
;; The order of atomic events inside a frame is significant. Within one input
;; frame the validator rejects mixed press/release edges for the same physical
;; key. Output frames may contain a down/up intent pair for the same key or
;; action, for example a tap-hold tap.
;;
;; Notes:
;; - We carry pk/kc validity checks here, not in the keymap/binding layer.
;; - Local andmap keeps the code portable across Scheme impls without it.

(define pk-min 0)
(define pk-max 255)
(define clock-modulus 65536)

(define (andmap p lst) ;; R7RS base lacks andmap; keep a tiny local version
  (let loop ((xs lst))
    (if (null? xs) #t (and (p (car xs)) (loop (cdr xs))))))

(define (filter p lst) ;; tiny filter to avoid external deps
  (let loop ((xs lst) (acc '()))
    (cond
      ((null? xs) (reverse acc))
      ((p (car xs)) (loop (cdr xs) (cons (car xs) acc)))
      (else (loop (cdr xs) acc)))))

(define (pk-valid? pk)
  (and (integer? pk) (<= pk-min pk pk-max)))

(define (layer-valid? L)
  (and (integer? L) (<= 0 L)))

(define (kc-valid? kc)
  (and (symbol? kc)
       (let ((s (symbol->string kc)))
         (and (<= 3 (string-length s))
              (string=? (substring s 0 3) "KC_")))))

(define (uid-valid? uid)
  (symbol? uid))

(define (action-name-valid? name)
  (symbol? name))

(define (action-arg-valid? arg)
  (integer? arg))

(define (ts-valid? ts)
  (and (integer? ts)
       (<= 0 ts)
       (< ts clock-modulus)))

(define (type? sym x)
  (and (pair? x)
       (symbol? (car x))
       (eq? (car x) sym)))

(define (ensure-type sym x)
  (ASSERT (type? sym x) (list "expected tagged value" sym x))
  x)

(define (make-frame kind ts events)
  (cons kind (cons ts events)))

(define (make-event kind . xs)
  (cons kind xs))

(define (filter-events frame . event-kinds)
  (make-frame (frame-kind frame)
              (frame-ts frame)
              (filter (lambda (event)
                        (memq (event-op event) event-kinds))
                      (frame-events frame))))

(define (observable-intents frame)
  (filter-events frame 'down 'up 'mod-down 'mod-up 'action))

(define (tagged-list? x)
  (and (list? x)
       (pair? x)
       (symbol? (car x))))

(define (frame-kind frame) (car frame))
(define (frame-ts frame) (cadr frame))
(define (frame-events frame) (cddr frame))

(define (event-op event) (car event))
(define (event-pk event) (cadr event))

(define (edge-event? event)
  (and (list? event)
       (pair? event)
       (= (length event) 2)
       (let ((op (event-op event))
             (pk (event-pk event)))
         (and (or (eq? op 'press) (eq? op 'release))
              (pk-valid? pk)))))

(define (intent-event? event)
  (and (list? event)
       (pair? event)
       (case (car event)
         ((down up)
          (and (= (length event) 2) (kc-valid? (cadr event))))
         ((action)
          (and (= (length event) 4)
               (let ((op (cadr event))
                     (name (caddr event))
                     (arg (cadddr event)))
                 (and (or (eq? op 'down) (eq? op 'up))
                      (action-name-valid? name)
                      (action-arg-valid? arg)))))
         ((mod-down mod-up)
          (and (= (length event) 2) (integer? (cadr event))))
         (else #f))))

(define (trace-event? event)
  (and (list? event)
       (pair? event)
       (case (car event)
         ((latch)
          (and (= (length event) 3)
               (let ((pk (car (cdr event)))
                     (uid (car (cdr (cdr event)))))
                 (and (pk-valid? pk)
                      (uid-valid? uid)))))
         ((add rem)
          (and (= (length event) 2)
               (layer-valid? (cadr event))))
         (else #f))))

(define (output-event? event)
  (or (intent-event? event)
      (trace-event? event)))

(define (conflicts? ops-eq? to-key events)
  ;; Detects whether both (press X) and (release X) appear for any X.
  (let loop ((rest events) (presses '()) (releases '()))
    (cond
      ((null? rest) #f)
      (else
        (let* ((event (car rest))
               (op (car event))
               (key (to-key event)))
          (cond
            ((eq? op 'press)
             (if (member key releases ops-eq?)
                 #t
                 (loop (cdr rest) (cons key presses) releases)))
            ((eq? op 'release)
             (if (member key presses ops-eq?)
                 #t
                 (loop (cdr rest) presses (cons key releases))))
            (else
              (loop (cdr rest) presses releases))))))))

(define (input-frame? frame)
  (and (tagged-list? frame)
       (pair? (cdr frame))
       (eq? (frame-kind frame) 'in)
       (ts-valid? (frame-ts frame))
       (let ((events (frame-events frame)))
         (and (andmap edge-event? events)
              (not (conflicts? equal? cadr events))))))

(define (output-frame? frame)
  (and (tagged-list? frame)
       (pair? (cdr frame))
       (eq? (frame-kind frame) 'out)
       (ts-valid? (frame-ts frame))
       (let ((events (frame-events frame)))
         (andmap output-event? events))))

(define (frame? frame)
  (or (input-frame? frame)
      (output-frame? frame)))

(define (ensure-frame frame)
  (ASSERT (frame? frame) (list "invalid frame" frame))
  frame)
