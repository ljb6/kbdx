(define-library (kbdx hid)
  (export hid-keycode->kc
          keycode->kc-symbol)
  (import (scheme base))
  (include "checker/hid.scm"))
