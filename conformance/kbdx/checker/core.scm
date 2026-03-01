;; Baseline binding language + ideal core (v0).

(define bind-trns 'trns)
(define bind-noop 'noop)

(define (bind-kc kc)
  (list 'kc kc))

(define (bind-mo L)
  (list 'mo L))

(define (binding-kc? b)
  (and (pair? b) (eq? (car b) 'kc) (= (length b) 2)))

(define (binding-mo? b)
  (and (pair? b) (eq? (car b) 'mo) (= (length b) 2)))

(define (binding-kc b) (cadr b))
(define (binding-layer b) (cadr b))

(define core-keymap-loc 'kbdx.core.keymap)              ; keymap (pure alist)
(define core-active-layers-loc 'kbdx.core.active-layers) ; list of active layers (top-first)
(define core-latch-loc 'kbdx.core.latch)                ; alist pk -> (bind-id . binding)
(define core-bind-counter-loc 'kbdx.core.bind-counter)  ; integer

(define (core-init! km)
  (INIT core-keymap-loc km)
  (INIT core-active-layers-loc '(0))
  (INIT core-latch-loc '())
  (INIT core-bind-counter-loc 0)
  #t)

(define (fresh-bind-id!)
  (let ((n (READ core-bind-counter-loc)))
    (WRITE core-bind-counter-loc (+ n 1))
    (string->symbol (string-append "B" (number->string n)))))

(define (remove-first x lst)
  (let loop ((rest lst) (acc '()) (removed? #f))
    (cond
      ((null? rest) (reverse acc))
      ((and (not removed?) (equal? (car rest) x))
       (loop (cdr rest) acc #t))
      (else (loop (cdr rest) (cons (car rest) acc) removed?)))))

(define (resolve-binding pk)
  (let* ((km (READ core-keymap-loc))
         (layers (READ core-active-layers-loc)))
    (let loop ((ls layers))
      (cond
        ((null? ls) bind-noop)
        (else
          (let* ((L (car ls))
                 (b (keymap-ref km L pk bind-trns)))
            (if (eq? b bind-trns)
                (loop (cdr ls))
                b)))))))

(define (latch! pk bind-id binding)
  (let ((latched (READ core-latch-loc)))
    (WRITE core-latch-loc (cons (cons pk (cons bind-id binding))
                                (alist-delete pk latched equal?)))))

(define (unlatch! pk)
  (let ((latched (READ core-latch-loc)))
    (WRITE core-latch-loc (alist-delete pk latched equal?))))

(define (lookup-latched pk)
  (let ((p (assoc pk (READ core-latch-loc))))
    (and p (cdr p))))

(define (binding-press! pk t binding)
  (cond
    ((eq? binding bind-noop) #t)
    ((binding-kc? binding)
     (emit! (ev-out-down (binding-kc binding) t)))
    ((binding-mo? binding)
     (let ((L (binding-layer binding)))
       (emit! (ev-int-layer-on L t))
       (WRITE core-active-layers-loc (cons L (READ core-active-layers-loc)))))
    (else
      (ASSERT #f "unknown binding"))))

(define (binding-release! pk t binding)
  (cond
    ((eq? binding bind-noop) #t)
    ((binding-kc? binding)
     (emit! (ev-out-up (binding-kc binding) t)))
    ((binding-mo? binding)
     (let* ((L (binding-layer binding))
            (layers (READ core-active-layers-loc)))
       (emit! (ev-int-layer-off L t))
       (WRITE core-active-layers-loc (remove-first L layers))))
    (else
      (ASSERT #f "unknown binding"))))

(define (core-handle-in! ev)
  (cond
    ((ev-in-down? ev)
     (let* ((pk (ev-pk ev))
            (t (ev-t ev))
            (binding (resolve-binding pk))
            (bind-id (fresh-bind-id!)))
       (latch! pk bind-id binding)
       (emit! (ev-int-bind pk bind-id t))
       (binding-press! pk t binding)))

    ((ev-in-up? ev)
     (let* ((pk (ev-pk ev))
            (t (ev-t ev))
            (latched (lookup-latched pk)))
       (when (not latched)
         (ASSUME #f))
       (binding-release! pk t (cdr latched))
       (unlatch! pk)))

    (else
      (ASSERT #f "core-handle-in!: expected input event"))))
