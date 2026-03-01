;; Key binding algebra events v1 (grouped actions per tick), assuming R7RS.
;; - One tick per event; all actions in the list share that timestamp.
;; - Actions keep the left-to-right order provided.
;; - Environment/model promise: within a single event we never mix up/down
;;   for the same pk/kc; the validator rejects such conflicts.
;; Shapes:
;;   (in  t (down pk) (up pk) ...)
;;   (out t (down kc) (up kc) (bind pk b) (on L) (off L) ...)
;; Notes:
;; - We carry pk/kc validity checks here, not in the keymap/binding layer.
;; - Local andmap keeps the code portable across Scheme impls without it.

(define ev-pk-min 0)
(define ev-pk-max 255)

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

(define (t-valid? t)
  (integer? t))

(define (ev-in t . actions) (cons 'in (cons t actions)))
(define (ev-out t . actions) (cons 'out (cons t actions)))

(define (act-pk-down pk) (list 'down pk))
(define (act-pk-up pk) (list 'up pk))
(define (act-kc-down kc) (list 'down kc))
(define (act-kc-up kc) (list 'up kc))
(define (act-bind pk b) (list 'bind pk b))
(define (act-layer-on L) (list 'on L))
(define (act-layer-off L) (list 'off L))

;; Convenience constructors for common out events.
(define (ev-out-down kc t) (ev-out t (act-kc-down kc)))
(define (ev-out-up kc t)   (ev-out t (act-kc-up kc)))
(define (ev-int-bind pk b t) (ev-out t (act-bind pk b)))
(define (ev-int-layer-on L t) (ev-out t (act-layer-on L)))
(define (ev-int-layer-off L t) (ev-out t (act-layer-off L)))

(define (ev? x)
  (and (list? x)
       (pair? x)
       (symbol? (car x))))

(define (ev-kind ev) (car ev))
(define (ev-t ev) (cadr ev))
(define (ev-actions ev) (cddr ev))

(define (ev-in? ev) (and (ev? ev) (eq? (ev-kind ev) 'in)))
(define (ev-out? ev) (and (ev? ev) (eq? (ev-kind ev) 'out)))

;; Convenience selectors/predicates for common single-action input events.
(define (ev-in-down? ev)
  (and (ev-in? ev)
       (let ((acts (ev-actions ev)))
         (and (pair? acts)
              (pair? (car acts))
              (eq? (car (car acts)) 'down)))))

(define (ev-in-up? ev)
  (and (ev-in? ev)
       (let ((acts (ev-actions ev)))
         (and (pair? acts)
              (pair? (car acts))
              (eq? (car (car acts)) 'up)))))

(define (ev-pk ev)
  (and (ev-in? ev)
       (let* ((acts (ev-actions ev))
              (act (and (pair? acts) (car acts))))
         (and (pair? act)
              (pair? (cdr act))
              (car (cdr act))))))

(define (in-action-valid? act)
  (and (pair? act)
       (= (length act) 2)
       (let ((op (car act))
             (pk (cadr act)))
         (and (or (eq? op 'down) (eq? op 'up))
              (pk-valid? pk)))))

(define (out-action-valid? act)
  (and (pair? act)
       (case (car act)
         ((down up)
          (and (= (length act) 2) (kc-valid? (cadr act))))
         ((bind)
          (and (= (length act) 3)
               (let ((pk (car (cdr act)))
                     (b (car (cdr (cdr act)))))
                 (and (pk-valid? pk)
                      (bind-valid? b)))))
         ((on off)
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

(define (ev-valid? ev)
  (and (ev? ev)
       (t-valid? (ev-t ev))
       (let ((acts (ev-actions ev)))
         (and (not (null? acts))
              (case (ev-kind ev)
                ((in)
                 (and (andmap in-action-valid? acts)
                      (not (conflicts? equal? cadr acts))))
                ((out)
                 (and (andmap out-action-valid? acts)
                      (not (conflicts? equal? cadr (filter (lambda (a) (or (eq? (car a) 'down)
                                                                           (eq? (car a) 'up)))
                                                         acts)))))
                (else #f))))))

(define (ev-assert-valid ev)
  (unless (ev-valid? ev)
    (error "invalid event" ev))
  ev)
