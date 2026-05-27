;; Frame/event vocabulary shared by the model, validators, and SUT adapter.
;;
;; A frame is a timestamped group of atomic events. The scanner reports one
;; input frame after each scan phase, containing all physical transitions
;; observed during that phase:
;;
;;   (in  ts event ...)
;;
;; The binder/model emits output frames at the same boundary:
;;
;;   (out ts event ...)
;;
;; Atomic events inside an input frame are physical key transitions:
;;
;;   (down pk)
;;   (up pk)
;;
;; Atomic events inside an output frame are key/action outputs or model trace
;; markers:
;;
;;   (down kc)
;;   (up kc)
;;   (action down name arg)
;;   (action up name arg)
;;   (bind pk uid)
;;   (add layer)
;;   (rem layer)
;;
;; The frame timestamp is the scanner/binder boundary time. An empty input frame
;; `(in ts)` is a scan with no physical transitions; it is still meaningful
;; because time-dependent behavior such as tap-hold timeouts can fire.
;;
;; The order of atomic events inside a frame is significant. Within one input
;; frame the validator rejects mixed up/down transitions for the same physical
;; key. Output frames may contain a down/up pair for the same key or action, for
;; example a tap-hold tap.
;;
;; Notes:
;; - We carry pk/kc validity checks here, not in the keymap/binding layer.
;; - Local andmap keeps the code portable across Scheme impls without it.

(define ev-pk-min 0)
(define ev-pk-max 255)
(define ev-clock-modulus 65536)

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
  (and (integer? pk) (<= ev-pk-min pk ev-pk-max)))

(define (layer-valid? L)
  (and (integer? L) (<= 0 L)))

(define (kc-valid? kc)
  (and (symbol? kc)
       (let ((s (symbol->string kc)))
         (and (<= 3 (string-length s))
              (string=? (substring s 0 3) "KC_")))))

(define (bind-valid? b)
  (symbol? b))

(define (action-name-valid? name)
  (symbol? name))

(define (action-arg-valid? arg)
  (integer? arg))

(define (ts-valid? ts)
  (and (integer? ts)
       (<= 0 ts)
       (< ts ev-clock-modulus)))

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

(define (ev? x)
  (and (list? x)
       (pair? x)
       (symbol? (car x))))

(define (frame-kind frame) (car frame))
(define (frame-ts frame) (cadr frame))
(define (frame-events frame) (cddr frame))

(define (event-op event) (car event))
(define (event-pk event) (cadr event))

(define (input-frame? frame) (and (ev? frame) (eq? (frame-kind frame) 'in)))
(define (output-frame? frame) (and (ev? frame) (eq? (frame-kind frame) 'out)))

(define ev-in? input-frame?)
(define ev-out? output-frame?)

;; Convenience selectors/predicates for common single-action input events.
(define (ev-in-down? frame)
  (and (input-frame? frame)
       (let ((events (frame-events frame)))
         (and (pair? events)
              (pair? (car events))
              (eq? (event-op (car events)) 'down)))))

(define (ev-in-up? frame)
  (and (input-frame? frame)
       (let ((events (frame-events frame)))
         (and (pair? events)
              (pair? (car events))
              (eq? (event-op (car events)) 'up)))))

(define (ev-pk frame)
  (and (input-frame? frame)
       (let* ((events (frame-events frame))
              (event (and (pair? events) (car events))))
         (and (pair? event)
              (pair? (cdr event))
              (event-pk event)))))

(define (in-action-valid? act)
  (and (pair? act)
       (= (length act) 2)
       (let ((op (event-op act))
             (pk (event-pk act)))
         (and (or (eq? op 'down) (eq? op 'up))
              (pk-valid? pk)))))

(define (out-action-valid? act)
  (and (pair? act)
       (case (car act)
         ((down up)
          (and (= (length act) 2) (kc-valid? (cadr act))))
         ((action)
          (and (= (length act) 4)
               (let ((op (cadr act))
                     (name (caddr act))
                     (arg (cadddr act)))
                 (and (or (eq? op 'down) (eq? op 'up))
                      (action-name-valid? name)
                      (action-arg-valid? arg)))))
         ((bind)
          (and (= (length act) 3)
               (let ((pk (car (cdr act)))
                     (b (car (cdr (cdr act)))))
                 (and (pk-valid? pk)
                      (bind-valid? b)))))
         ((add rem)
          (and (= (length act) 2)
               (layer-valid? (cadr act))))
         (else #f))))

(define (conflicts? ops-eq? to-key actions)
  ;; Detects whether both (down X) and (up X) appear for any X.
  (let loop ((rest actions) (downs '()) (ups '()))
    (cond
      ((null? rest) #f)
      (else
        (let* ((act (car rest))
               (op (car act))
               (key (to-key act)))
          (cond
            ((eq? op 'down)
             (if (member key ups ops-eq?)
                 #t
                 (loop (cdr rest) (cons key downs) ups)))
            ((eq? op 'up)
             (if (member key downs ops-eq?)
                 #t
                 (loop (cdr rest) downs (cons key ups))))
            (else
              (loop (cdr rest) downs ups))))))))

(define (ev-valid? frame)
  (and (ev? frame)
       (ts-valid? (frame-ts frame))
       (let ((events (frame-events frame)))
         (case (frame-kind frame)
           ((in)
            (and (andmap in-action-valid? events)
                 (not (conflicts? equal? cadr events))))
           ((out)
            (andmap out-action-valid? events))
           (else #f)))))

(define (ev-assert-valid frame)
  (unless (ev-valid? frame)
    (error "invalid event" frame))
  frame)
