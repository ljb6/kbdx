;; Trace utilities (stored in shared memory under location 'trace).

(define (trace-init!)
  (INIT 'trace '()))

(define (trace-push! ev)
  (RMW (lambda (old new-ev) (cons new-ev old)) 'trace ev)
  #t)

(define (trace->list)
  (reverse (READ 'trace)))

