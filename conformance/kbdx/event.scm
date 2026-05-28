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

(define (bind-valid? b)
  (symbol? b))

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

(define (observable-output frame)
  (filter-events frame 'down 'up 'action))

(define (tagged-list? x)
  (and (list? x)
       (pair? x)
       (symbol? (car x))))

(define (frame-kind frame) (car frame))
(define (frame-ts frame) (cadr frame))
(define (frame-events frame) (cddr frame))

(define (event-op event) (car event))
(define (event-pk event) (cadr event))

(define (input-event? event)
  (and (list? event)
       (pair? event)
       (= (length event) 2)
       (let ((op (event-op event))
             (pk (event-pk event)))
         (and (or (eq? op 'down) (eq? op 'up))
              (pk-valid? pk)))))

(define (output-event? event)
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
         ((bind)
          (and (= (length event) 3)
               (let ((pk (car (cdr event)))
                     (b (car (cdr (cdr event)))))
                 (and (pk-valid? pk)
                      (bind-valid? b)))))
         ((add rem)
          (and (= (length event) 2)
               (layer-valid? (cadr event))))
         (else #f))))

(define (conflicts? ops-eq? to-key events)
  ;; Detects whether both (down X) and (up X) appear for any X.
  (let loop ((rest events) (downs '()) (ups '()))
    (cond
      ((null? rest) #f)
      (else
        (let* ((event (car rest))
               (op (car event))
               (key (to-key event)))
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

(define (input-frame? frame)
  (and (tagged-list? frame)
       (pair? (cdr frame))
       (eq? (frame-kind frame) 'in)
       (ts-valid? (frame-ts frame))
       (let ((events (frame-events frame)))
         (and (andmap input-event? events)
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

(define (assert-frame frame)
  (unless (frame? frame)
    (error "invalid frame" frame))
  frame)
