;; Debug/diagnostics helpers for kbdx.
;;
;; - kb-assert: wraps (tmc) ASSERT but captures failure info (trace + repro token).
;; - kb-choose1: wraps (tmc) CHOOSE to record branch indices, and optionally replay them.

(define *kb-last-failure* #f) ; #f | alist: (msg . ...) (trace . ...) (repro . ...)

(define (kb-last-failure) *kb-last-failure*)
(define (kb-last-failure-message)
  (and *kb-last-failure* (cdr (assoc 'msg *kb-last-failure*))))
(define (kb-last-failure-trace)
  (and *kb-last-failure* (cdr (assoc 'trace *kb-last-failure*))))
(define (kb-last-failure-repro)
  (and *kb-last-failure* (cdr (assoc 'repro *kb-last-failure*))))
(define (kb-clear-last-failure!) (set! *kb-last-failure* #f))

;; Repro token support (currently: kbdx-level CHOOSE decisions).
;;
;; Token/log entries are (md idx max), where:
;; - md  is a small symbol describing the choice site,
;; - idx is the selected option index,
;; - max is (length options)-1 at that choice site.
(define *kb-repro-token* '())
(define *kb-repro-rest* '())
(define *kb-repro-log* '())

(define (kb-repro-set-token! tok)
  (set! *kb-repro-token* (if (list? tok) tok '()))
  (set! *kb-repro-rest* *kb-repro-token*)
  #t)

(define (kb-repro-begin-execution!)
  (set! *kb-repro-log* '())
  (set! *kb-repro-rest* *kb-repro-token*)
  #t)

(define (kb-repro-token)
  (reverse *kb-repro-log*))

(define (kb-index-of x xs)
  (let loop ((rest xs) (i 0))
    (cond
      ((null? rest) #f)
      ((equal? (car rest) x) i)
      (else (loop (cdr rest) (+ i 1))))))

(define (kb-record-choice! md idx max)
  (set! *kb-repro-log* (cons (list md idx max) *kb-repro-log*))
  #t)

(define (kb-next-replay! md max)
  (when (null? *kb-repro-rest*)
    (error "kbdx repro token exhausted" md))
  (let* ((entry (car *kb-repro-rest*))
         (md2 (and (pair? entry) (car entry)))
         (idx2 (and (pair? entry) (pair? (cdr entry)) (cadr entry)))
         (max2 (and (pair? entry) (pair? (cdr entry)) (pair? (cddr entry)) (caddr entry))))
    (when (not (and (symbol? md2) (integer? idx2) (integer? max2)))
      (error "kbdx repro token: malformed entry" entry))
    (when (not (eq? md2 md))
      (error "kbdx repro token: choice site mismatch" md md2))
    (when (not (= max2 max))
      (error "kbdx repro token: option-count mismatch" md max max2))
    (set! *kb-repro-rest* (cdr *kb-repro-rest*))
    idx2))

(define (kb-choose1 md options)
  (when (not (symbol? md))
    (error "kb-choose1: md must be a symbol" md))
  (when (null? options)
    (error "kb-choose1: empty options" md))
  (let* ((max (- (length options) 1))
         (idx (if (null? *kb-repro-token*)
                  (let* ((picked (apply CHOOSE options))
                         (i (kb-index-of picked options)))
                    (when (not (integer? i))
                      (error "kb-choose1: could not recover choice index" md picked options))
                    i)
                  (kb-next-replay! md max))))
    (when (or (< idx 0) (> idx max))
      (error "kb-choose1: index out of bounds" md idx max))
    (kb-record-choice! md idx max)
    (list-ref options idx)))

(define (kb-capture-failure! msg)
  (let ((tr '()))
    (guard (ex (else (set! tr '())))
      (parameterize ((*in-atomic-block* #t))
        (set! tr (trace->list))))
    (set! *kb-last-failure*
          (list (cons 'msg msg)
                (cons 'trace tr)
                (cons 'repro (kb-repro-token))))
    (display "== KBDX FAILURE ==\n")
    (display "msg: ") (write msg) (newline)
    (display "repro: ") (write (kb-last-failure-repro)) (newline)
    (display "trace: ") (write tr) (newline)
    #t))

(define (kb-assert cnd msg)
  (unless cnd
    (kb-capture-failure! msg)
    (ASSERT #f msg)))
