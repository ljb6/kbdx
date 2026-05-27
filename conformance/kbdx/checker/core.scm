;; Baseline binding language + ideal core (v0).

(define (make-binding sym . xs)
  (cons sym xs))

(define (binding-kc? b)
  (and (pair? b) (eq? (car b) 'kc) (= (length b) 2)))

(define (binding-mo? b)
  (and (pair? b) (eq? (car b) 'mo) (= (length b) 2)))

(define (binding-nop? b)
  (and (pair? b) (eq? (car b) 'nop) (null? (cdr b))))

(define (binding-trns? b)
  (and (pair? b) (eq? (car b) 'trns) (null? (cdr b))))

(define (binding-kc b) (cadr b))
(define (binding-layer b) (cadr b))

(define core-keymap-loc 'kbdx.core.keymap)              ; keymap (pure alist)
(define core-active-layers-loc 'kbdx.core.active-layers) ; list of active layers (top-first)
(define core-latch-loc 'kbdx.core.latch)                ; alist pk -> (uid . binding)
(define core-uid-counter-loc 'kbdx.core.uid-counter)  ; integer

(define (core-init! km)
  (INIT core-keymap-loc km)
  (INIT core-active-layers-loc '(0))
  (INIT core-latch-loc '())
  (INIT core-uid-counter-loc 0)
  #t)

(define (new-uid!)
  (let ((n (READ core-uid-counter-loc)))
    (WRITE core-uid-counter-loc (+ n 1))
    (string->symbol (string-append "U" (number->string n)))))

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
        ((null? ls) (make-binding 'nop))
        (else
          (let* ((L (car ls))
                 (b (keymap-ref km L pk (make-binding 'trns))))
            (if (binding-trns? b)
                (loop (cdr ls))
                b)))))))

(define (latch! pk uid binding)
  (let ((latched (READ core-latch-loc)))
    (WRITE core-latch-loc (cons (cons pk (cons uid binding))
                                (alist-delete pk latched equal?)))))

(define (unlatch! pk)
  (let ((latched (READ core-latch-loc)))
    (WRITE core-latch-loc (alist-delete pk latched equal?))))

(define (lookup-latched pk)
  (let ((p (assoc pk (READ core-latch-loc))))
    (and p (cdr p))))

(define (binding-press! pk ts binding)
  (cond
    ((binding-nop? binding) #t)
    ((binding-kc? binding)
     (emit! (make-frame 'out ts (list (make-event 'down (binding-kc binding))))))
    ((binding-mo? binding)
     (let ((L (binding-layer binding)))
       (emit! (make-frame 'out ts (list (make-event 'add L))))
       (WRITE core-active-layers-loc (cons L (READ core-active-layers-loc)))))
    (else
      (ASSERT #f "unknown binding"))))

(define (binding-release! pk ts binding)
  (cond
    ((binding-nop? binding) #t)
    ((binding-kc? binding)
     (emit! (make-frame 'out ts (list (make-event 'up (binding-kc binding))))))
    ((binding-mo? binding)
     (let* ((L (binding-layer binding))
            (layers (READ core-active-layers-loc)))
       (emit! (make-frame 'out ts (list (make-event 'rem L))))
       (WRITE core-active-layers-loc (remove-first L layers))))
    (else
      (ASSERT #f "unknown binding"))))

(define (core-handle-in! ev)
  (cond
    ((ev-in-down? ev)
     (let* ((pk (ev-pk ev))
            (ts (frame-ts ev))
            (binding (resolve-binding pk))
            (uid (new-uid!)))
       (latch! pk uid binding)
       (emit! (make-frame 'out ts (list (make-event 'bind pk uid))))
       (binding-press! pk ts binding)))

    ((ev-in-up? ev)
     (let* ((pk (ev-pk ev))
            (ts (frame-ts ev))
            (latched (lookup-latched pk)))
       (when (not latched)
         (ASSUME #f))
       (binding-release! pk ts (cdr latched))
       (unlatch! pk)))

    (else
      (ASSERT #f "core-handle-in!: expected input event"))))
