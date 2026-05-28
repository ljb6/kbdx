(import (scheme base)
        (scheme load)
        (scheme process-context)
        (scheme write))

(define (load-harness-lib!)
  (let ((args (command-line)))
    (cond
      ((>= (length args) 2)
       (load (cadr args)))
      ((= (length args) 1)
       (load (car args)))
      (else
      (error "usage: ps2mouse_test.scm <ffi-dso>"))
    )))

(define checks 0)

(define (repr x)
  (cond
    ((boolean? x) (if x "#t" "#f"))
    ((number? x) (number->string x))
    (else "<obj>")))

(define (check=? expected actual)
  (cond
    ((and (number? expected) (number? actual)) (= expected actual))
    ((and (boolean? expected) (boolean? actual)) (eq? expected actual))
    (else (equal? expected actual))))

(define (check-equal name expected actual)
  (set! checks (+ checks 1))
  (if (not (check=? expected actual))
    (error (string-append "FAIL: " name
                          " expected=" (repr expected)
                          " actual=" (repr actual)))))

(load-harness-lib!)

(let ((m (ps2mouse-make))
      (report (ps2mouse_report-make))
      (cfg (ps2mouse_config-make)))
  (ps2mouse_init m)
  (ps2mouse_config m cfg)
  (check-equal "default smoothing level" 2
    (ps2mouse_config-smooth_level cfg))
  (check-equal "default deadzone" 1
    (ps2mouse_config-deadzone cfg))
  (ps2mouse_smooth m -2)
  (check-equal "feed header" PS2MOUSE_MORE
    (ps2mouse_feed m #x08))
  (check-equal "feed x" PS2MOUSE_MORE
    (ps2mouse_feed m #x05))
  (check-equal "feed y" PS2MOUSE_REPORT
    (ps2mouse_feed m #x03))
  (ps2mouse_report m report)
  (check-equal "report is movement" #f
    (ps2mouse_report-scroll report))
  (check-equal "report x" -5
    (ps2mouse_report-x report))
  (check-equal "report y" 3
    (ps2mouse_report-y report))
  (ps2mouse_report-destroy report)
  (ps2mouse_config-destroy cfg)
  (ps2mouse-destroy m))

(display "OK ")
(write checks)
(display " checks")
(newline)
