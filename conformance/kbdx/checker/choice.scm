;; Small nondeterministic choice helpers for TMC generators.

(define (choose-one options)
  (ASSERT (not (null? options)) "choose-one: empty options")
  (apply CHOOSE options))

(define (choose-int lo hi)
  (ASSERT (<= lo hi) "choose-int: invalid range")
  (apply CHOOSE (iota (+ 1 (- hi lo)) lo)))

(define (choose-distinct-keys n candidates)
  (ASSERT (<= n (length candidates)) "choose-distinct-keys: not enough candidates")
  (let loop ((k n) (pool candidates) (acc '()))
    (if (= k 0)
        (reverse acc)
        (let ((pk (choose-one pool)))
          (loop (- k 1) (delete pk pool) (cons pk acc))))))

(define (remove-keys xs rem)
  (fold (lambda (pk acc) (delete pk acc)) xs rem))
