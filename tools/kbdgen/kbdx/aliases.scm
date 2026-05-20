(define *kbdx-aliases* '())

(define-syntax define-alias
  (syntax-rules ()
    ((_ name binding)
     (kbdx-register-alias! 'name binding))))

(define (kbdx-alias-name->string name)
  (cond
    ((string? name) name)
    ((symbol? name) (symbol->string name))
    ((number? name) (number->string name))
    ((char? name) (string name))
    (else (die "alias name must be a symbol, string, number, or char, got: " name))))

(define (kbdx-find-alias-entry label)
  (let loop ((xs *kbdx-aliases*))
    (cond
      ((null? xs) #f)
      ((string=? label (caar xs)) (car xs))
      (else (loop (cdr xs))))))

(define (kbdx-register-alias!* name binding record?)
  (let* ((label (kbdx-alias-name->string name))
         (existing (kbdx-find-alias-entry label)))
    (cond
      ((not existing)
       (set! *kbdx-aliases* (cons (cons label binding) *kbdx-aliases*))
       (when record?
         (kbdx-catalog-register-alias! label binding))
       binding)
      ((equal? (cdr existing) binding)
       (when record?
         (kbdx-catalog-register-alias! label binding))
       binding)
      (else
       (die "conflicting alias definition for " label ": "
            (cdr existing) " vs " binding)))))

(define (kbdx-register-alias! name binding)
  (kbdx-register-alias!* name binding #t))

(define (kbdx-register-alias-group! name)
  (let ((group (kbdx-alias-group-ref name)))
    (unless group
      (die "unknown alias group: " name))
    (kbdx-catalog-register-alias-group! name)
    (for-each
      (lambda (entry)
        (kbdx-register-alias!* (car entry) (cadr entry) #f))
      (list-ref group 3))))

(define (lookup-alias label)
  (let ((entry (kbdx-find-alias-entry label)))
    (and entry (cdr entry))))

(define (kbdx-alias-reference? x)
  (or (string? x) (symbol? x) (number? x) (char? x)))

(define (alias->binding alias)
  (let resolve ((name alias) (seen '()))
    (let ((key (kbdx-alias-name->string name)))
      (when (let loop ((xs seen))
              (cond
                ((null? xs) #f)
                ((string=? key (car xs)) #t)
                (else (loop (cdr xs)))))
        (die "alias cycle involving: " key))
      (let ((alias (lookup-alias key)))
        (cond
          ((not alias)
           (kbdx-default-alias->binding key))
          ((or (binding-none? alias) (pair? alias))
           alias)
          ((kbdx-alias-reference? alias)
           (resolve alias (cons key seen)))
          (else
           (die "alias " key " must resolve to a binding form or alias name, got: "
                alias)))))))
