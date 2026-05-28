(define FNV32-OFFSET 2166136261)
(define FNV32-PRIME 16777619)
(define U32-MODULUS 4294967296)

(define (fnv1a32 str)
  (let loop ((i 0) (h FNV32-OFFSET))
    (if (= i (string-length str))
        h
        (loop (+ i 1)
              (modulo (* (bitwise-xor h (char->integer (string-ref str i)))
                         FNV32-PRIME)
                      U32-MODULUS)))))
