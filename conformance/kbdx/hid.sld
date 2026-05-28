(define-library (kbdx hid)
  (export hid-keycode->kc
          keycode->kc-symbol)
  (import (scheme base))
  (include "hid.scm"))
