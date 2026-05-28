;; Pure helpers for keymap construction/lookup.
;;
;; Representation: alist mapping (cons L pk) -> binding

(define (keymap-empty) '())

(define (keymap-bind km L pk binding)
  (let ((k (cons L pk)))
    (cons (cons k binding) (alist-delete k km equal?))))

(define (keymap-ref km L pk default)
  (let ((p (assoc (cons L pk) km)))
    (if p (cdr p) default)))
