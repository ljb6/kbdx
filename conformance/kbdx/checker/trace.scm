;; Trace utilities (stored in shared memory under location 'trace).

(define (trace-init!)
  (INIT 'trace '()))

(define (trace-push! frame)
  (RMW (lambda (old new-frame) (cons new-frame old)) 'trace frame)
  #t)

(define (trace->list)
  (reverse (READ 'trace)))

