;; Generic frame/channel helpers for conformance stream comparisons.

(define (send-observable-intents ch frame)
  (SEND ch (observable-intents frame)))

(define (recv-pair left right count)
  (let ((l (RECV left count))
        (r (RECV right count)))
    (values l r)))
