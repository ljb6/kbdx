#!/usr/bin/env chibi-scheme
;; kbdgen.scm - generate C keymap/config from Scheme
;;
;; Minimal, self-contained generator intended for use with chibi-scheme.
;;
;; The file is organized in a few layers:
;;   1. tiny utility/validation helpers
;;   2. binding/layer primitives shared by every keyboard
;;   3. parsing of the top-level `(keyboard ...)` description
;;   4. emission of C/config output
;;   5. a tiny command-line frontend

(import (scheme base)
        (scheme char)
        (scheme cxr)
        (scheme file)
        (scheme process-context)
        (scheme read)
        (scheme write))

(define kbdx-km-size 128)

;; -----------------------------------------------------------------------------
;; helpers
;; -----------------------------------------------------------------------------

(define (die . xs)
  ;; Crash early with a readable message. kbdgen is intentionally strict, so
  ;; malformed keyboard descriptions fail fast instead of generating bad C.
  (for-each (lambda (x) (display x (current-error-port))) xs)
  (newline (current-error-port))
  (exit 1))

(define (ensure-list x what)
  ;; Validate that X is a proper list-ish form before destructuring it.
  (unless (pair? x)
    (die what ": expected list, got: " x))
  x)

(define (ensure-symbol x what)
  ;; Validate symbolic DSL tokens such as `layer`, `id`, or slot names.
  (unless (symbol? x)
    (die what ": expected symbol, got: " x))
  x)

(define (ensure-int x what)
  ;; Layer ids, matrix coordinates, and action arguments are all non-negative.
  (unless (and (integer? x) (>= x 0))
    (die what ": expected non-negative integer, got: " x))
  x)

(define (read-one path)
  ;; Read exactly one top-level form from PATH. The generator currently treats
  ;; the input file as a single Scheme datum:
  ;;   - (keyboard ...)
  (call-with-input-file path
    (lambda (in)
      (let ((x (read in)))
        (when (eof-object? x) (die "empty input: " path))
        x))))

(define (write-file path thunk)
  ;; Rewrite PATH from scratch so generated output never leaves stale content.
  (when (file-exists? path) (delete-file path))
  (call-with-output-file path (lambda (out) (thunk out))))

(define (string-prefix? pre s)
  ;; Small local prefix check to avoid pulling in extra string libraries.
  (let ((n (string-length pre)))
    (and (>= (string-length s) n) (string=? (substring s 0 n) pre))))

(define (string-suffix? suf s)
  ;; Small local suffix check used for file extension validation.
  (let ((n (string-length suf))
        (m (string-length s)))
    (and (>= m n) (string=? (substring s (- m n) m) suf))))

(define (string-last-index s ch)
  ;; Find the last occurrence of CH in S, or #f when absent.
  (let loop ((i (- (string-length s) 1)))
    (cond
      ((< i 0) #f)
      ((char=? (string-ref s i) ch) i)
      (else (loop (- i 1))))))

(define (path-basename s)
  ;; Drop any leading directory components from an input path.
  (let ((slash (string-last-index s #\/)))
    (if slash
        (substring s (+ slash 1) (string-length s))
        s)))

(define (strip-extension s ext)
  ;; Remove EXT from the end of S when present; otherwise leave S unchanged.
  (let* ((n (string-length s))
         (m (string-length ext)))
    (if (and (>= n m)
             (string=? (substring s (- n m) n) ext))
        (substring s 0 (- n m))
        s)))

(define (ascii-upper s)
  ;; Uppercase a token before mapping it to the firmware naming convention.
  (list->string
    (map char-upcase (string->list s))))

(define (rewrite-key-token s)
  ;; Map punctuation spellings used in the DSL to the firmware token names.
  (cond
    ((string=? s "-") "MINUS")
    ((string=? s "=") "EQUAL")
    ((string=? s "/") "SLASH")
    ((string=? s "\\") "BACKSLASH")
    ((string=? s "[") "LEFT_BRACKET")
    ((string=? s "]") "RIGHT_BRACKET")
    ((string=? s ";") "SEMICOLON")
    ((string=? s "'") "QUOTE")
    ((string=? s ",") "COMMA")
    ((string=? s ".") "PERIOD")
    ((string=? s "`") "GRAVE")
    (else #f)))

(define (canonical-keycode x)
  ;; Accept bare tokens like A, F10, LEFT_BRACKET, or punctuation.
  (cond
    ((symbol? x)
     (let* ((s (symbol->string x))
            (s2 (or (rewrite-key-token s) s)))
       (when (string-prefix? "KEY_" s2)
         (die "invalid key token: " x " (use bare key names inside (KEY ...))"))
       (string->symbol (string-append "KEY_" (ascii-upper s2)))))
    ((integer? x)
     (let ((n x))
       (cond
         ((and (>= n 0) (<= n 9)) (string->symbol (string-append "KEY_" (number->string n))))
         (else (die "unsupported numeric key token: " x)))))
    (else (die "invalid key token: " x))))

(define (canonical-mod x)
  ;; Accept only the modifier names supported by the current core model.
  (let ((sym (ensure-symbol x "MOD")))
    (cond
      ((eq? sym 'RIGHT_ALT) 'MOD_RALT)
      ((memq sym '(CTRL SHIFT ALT SUPER))
       (string->symbol (string-append "MOD_" (symbol->string sym))))
      (else
        (die "invalid modifier: " sym
             " (expected one of CTRL SHIFT ALT SUPER RIGHT_ALT)")))))

(define (kidx col row)
  ;; Match the firmware's compact 16-column key index encoding; see
  ;; `KIDX(col, row)` in `core/kidx.h`.
  (let ((c (ensure-int col "col"))
        (r (ensure-int row "row")))
    (when (or (> c 15) (> r 7)) (die "kidx out of range: (" c "," r ")"))
    (+ (* r 16) c)))

(define (binding-none? b)
  ;; The generator uses '_ as its internal "no binding here" marker.
  (eq? b '_))

;; -----------------------------------------------------------------------------
;; binding and layer primitives
;; -----------------------------------------------------------------------------

(define (binding->c b)
  ;; Convert the internal Scheme binding datum into the C initializer used by
  ;; the firmware. This is intentionally a one-way translation at the boundary:
  ;; helper code manipulates Scheme data, emitted firmware sees plain C.
  (cond
    ((binding-none? b) "N")
    ((and (pair? b) (eq? (car b) 'KEY))
     (string-append "K(" (symbol->string (canonical-keycode (cadr b))) ")"))
    ((and (pair? b) (eq? (car b) 'MOD))
     (string-append "M(" (symbol->string (canonical-mod (cadr b))) ")"))
    ((and (pair? b) (eq? (car b) 'ACT))
     (unless (= (length b) 3)
       (die "ACT expects (ACT function arg), got: " b))
     (let ((fn (ensure-symbol (cadr b) "ACT fn"))
           (arg (ensure-int (caddr b) "ACT arg")))
       (string-append "A(" (symbol->string fn) ", " (number->string arg) ")")))
    ((and (pair? b) (eq? (car b) 'MOMENT))
     (string-append "L(momentary, " (number->string (ensure-int (cadr b) "MOMENT layer")) ")"))
    ((and (pair? b) (eq? (car b) 'TOGGLE))
     (string-append "L(toggle, " (number->string (ensure-int (cadr b) "TOGGLE layer")) ")"))
    (else (die "unsupported binding: " b))))

(define (ensure-layer-name x what)
  ;; Validate symbolic layer names such as `base`, `fn`, or `custom`.
  (ensure-symbol x what))

(define (layer-form? x)
  ;; Recognize the built-in coordinate-based `(layer ...)` form.
  (and (pair? x) (eq? (car x) 'layer) (>= (length x) 2)))

(define (lookup-layer-index layer-map name what)
  ;; Resolve a symbolic layer name to the index assigned by source order.
  (let ((entry (assq (ensure-layer-name name what) layer-map)))
    (unless entry
      (die what ": unknown layer: " name))
    (cdr entry)))

(define (normalize-binding binding layer-map)
  ;; Lower symbolic layer references to numeric indices before C emission.
  (cond
    ((binding-none? binding) binding)
    ((and (pair? binding) (eq? (car binding) 'MOMENT))
     (unless (= (length binding) 2)
       (die "MOMENT expects (MOMENT layer), got: " binding))
     (list 'MOMENT
           (lookup-layer-index layer-map (cadr binding) "MOMENT layer")))
    ((and (pair? binding) (eq? (car binding) 'TOGGLE))
     (unless (= (length binding) 2)
       (die "TOGGLE expects (TOGGLE layer), got: " binding))
     (list 'TOGGLE
           (lookup-layer-index layer-map (cadr binding) "TOGGLE layer")))
    (else binding)))

(define (layer-set! layer-used layer-cells l col row binding)
  ;; Central write path for generated layer cells. All placements funnel
  ;; through here so overlap detection stays consistent no matter which helper
  ;; or DSL form produced the binding.
  (unless (binding-none? binding)
    (let* ((idx (kidx col row))
           (used (vector-ref layer-used l))
           (cells (vector-ref layer-cells l)))
      (if (vector-ref used idx)
          (die "overlap in layer " (number->string l) " at (" (number->string col) "," (number->string row) ")")
          (begin
            (vector-set! used idx #t)
            (vector-set! cells idx binding))))))

;; -----------------------------------------------------------------------------
;; top-level parsing
;; -----------------------------------------------------------------------------

(define (apply-layer-form! layer-used layer-cells names layer-map lf)
  ;; Built-in explicit-coordinate layer form:
  ;;   (layer base ((0 0) => (KEY ESCAPE)) ...)
  ;;
  ;; Source order defines layer indices; symbolic names keep the DSL readable.
  (ensure-list lf "layer")
  (let* ((name-sym (ensure-layer-name (cadr lf) "layer name"))
         (l (lookup-layer-index layer-map name-sym "layer name"))
         (bindings (cddr lf)))
    (vector-set! names l (symbol->string name-sym))
    (for-each
      (lambda (entry)
        (ensure-list entry "layer entry")
        (unless (and (= (length entry) 3) (eq? (cadr entry) '=>))
          (die "layer entry must look like: ((col row) => BINDING), got: " entry))
        (let* ((pos (car entry))
               (_ (ensure-list pos "pos"))
               (_2 (unless (= (length pos) 2) (die "pos must be (col row), got: " pos)))
               (col (ensure-int (car pos) "col"))
               (row (ensure-int (cadr pos) "row"))
               (binding (normalize-binding (caddr entry) layer-map)))
          (layer-set! layer-used layer-cells l col row binding)))
      bindings)))

(define (keyboard-form? x)
  ;; Recognize the canonical top-level `(keyboard ...)` wrapper.
  (and (pair? x) (eq? (car x) 'keyboard)))

(define (parse-keyboard form)
  ;; Parse the top-level keyboard description into the generator's internal
  ;; representation:
  ;;   (layer-count names used-vectors cell-vectors includes)
  (unless (keyboard-form? form)
    (die "expected top-level (keyboard ...), got: " form))
  (let* ((kb form)
         (xs (cdr kb))
         (includes '())
         (layer-forms '()))
    (for-each
      (lambda (x)
        (cond
          ((and (pair? x) (eq? (car x) 'include) (= (length x) 2))
           (let ((hdr (cadr x)))
             (unless (string? hdr)
               (die "include expects a string header path, got: " hdr))
             (set! includes (cons hdr includes))))
          ((layer-form? x) (set! layer-forms (cons x layer-forms)))
          (else
            (die "unsupported top-level keyboard form: " x))))
      xs)

    (let* ((layer-names
             (reverse
               (map (lambda (lf) (ensure-layer-name (cadr lf) "layer name"))
                    layer-forms)))
           (_ (let loop ((seen '()) (rest layer-names))
                (unless (null? rest)
                  (when (memq (car rest) seen)
                    (die "duplicate layer name: " (car rest)))
                  (loop (cons (car rest) seen) (cdr rest)))))
           (layer-map
             (let loop ((i 0) (rest layer-names) (acc '()))
               (if (null? rest)
                   (reverse acc)
                   (loop (+ i 1) (cdr rest) (cons (cons (car rest) i) acc)))))
           (layer-count (length layer-names))
           (layer-used (make-vector layer-count #f))
           (layer-cells (make-vector layer-count #f))
           (names (make-vector layer-count "")))
      (let loop ((i 0))
        (when (< i layer-count)
          (vector-set! layer-used i (make-vector kbdx-km-size #f))
          (vector-set! layer-cells i (make-vector kbdx-km-size '_))
          (loop (+ i 1))))

      ;; Apply built-in coordinate layers in source order.
      (for-each (lambda (lf) (apply-layer-form! layer-used layer-cells names layer-map lf))
        (reverse layer-forms))

      (list layer-count names layer-used layer-cells (reverse includes)))))

;; -----------------------------------------------------------------------------
;; emission
;; -----------------------------------------------------------------------------

(define (emit-keymap-c out names layer-used layer-cells includes)
  ;; Emit the generated C keymap table. At this point everything is already in
  ;; matrix-index form; emission is intentionally dumb and mechanical.
  (display "/* Generated by tools/kbdgen/kbdgen.scm */\n" out)
  (display "#include \"keymap.h\"\n" out)
  (for-each
    (lambda (hdr)
      (display "#include \"" out)
      (display hdr out)
      (display "\"\n" out))
    includes)
  (display "#include \"kidx.h\"\n\n" out)
  (display "const struct layer keymap[] KEYMAP_STORAGE = {\n" out)
  (let* ((layers (vector-length names))
         (km-size (vector-length (vector-ref layer-cells 0))))
    (let loop-layer ((l 0))
      (when (< l layers)
        (display "    {\n" out)
        (display "        " out) (write (vector-ref names l) out) (display ",\n" out)
        (display "        {\n" out)
        (display "            /* layer " out) (display (number->string l) out) (display " */\n" out)
        (let* ((used (vector-ref layer-used l))
               (cells (vector-ref layer-cells l)))
          (let loop-i ((i 0))
            (when (< i km-size)
              (when (vector-ref used i)
                (let ((col (modulo i 16))
                      (row (quotient i 16))
                      (b (vector-ref cells i)))
                  (display "            [KIDX(" out)
                  (display (number->string col) out)
                  (display ", " out)
                  (display (number->string row) out)
                  (display ")] = " out)
                  (display (binding->c b) out)
                  (display ",\n" out)))
              (loop-i (+ i 1)))))
        (display "        },\n" out)
        (display "    },\n" out)
        (loop-layer (+ l 1)))))
  (display "};\n" out))

(define (emit-config-h out layer-count cols rows)
  ;; Emit the small generated config header. Platform-specific storage macros
  ;; intentionally live elsewhere (for example, a keyboard's `kbdx.h`),
  ;; so this header is
  ;; now keyboard/layout-specific only.
  (display "#pragma once\n\n" out)
  (display "#define KEYMAP_LAYERS " out) (display (number->string layer-count) out) (newline out)
  (display "#define KB_COLS " out) (display (number->string cols) out) (newline out)
  (display "#define KB_ROWS " out) (display (number->string rows) out) (newline out))

;; -----------------------------------------------------------------------------
;; command-line frontend
;; -----------------------------------------------------------------------------

(define (main)
  ;; Tiny CLI frontend. The real work is in the helpers above; `main` just
  ;; accepts one keyboard description path and emits `<stem>.c` and `<stem>.h`
  ;; in the current directory.
  (let* ((args (cdr (command-line))))
    (unless (= (length args) 1)
      (die "usage: kbdgen <KEYBOARD.KBD>"))

    (let* ((input (car args))
           (_ (unless (string-suffix? ".kbd" input)
                (die "expected .kbd input, got: " input)))
           (stem (strip-extension (path-basename input) ".kbd"))
           (raw (read-one input))
           (parsed (parse-keyboard raw))
           (layer-count (car parsed))
           (names (cadr parsed))
           (layer-used (caddr parsed))
           (layer-cells (cadddr parsed))
           (includes (car (cddddr parsed)))
           (max-col 0)
           (max-row 0))

      (let* ((layers (vector-length layer-used))
             (km-size (vector-length (vector-ref layer-used 0))))
        (let loop-l ((l 0))
          (when (< l layers)
            (let ((used (vector-ref layer-used l)))
              (let loop-i ((i 0))
                (when (< i km-size)
                  (when (vector-ref used i)
                    (let ((col (modulo i 16))
                          (row (quotient i 16)))
                      (set! max-col (max max-col col))
                      (set! max-row (max max-row row))))
                  (loop-i (+ i 1)))))
            (loop-l (+ l 1)))))
      (write-file (string-append stem ".c")
                  (lambda (out)
                    (emit-keymap-c out names layer-used layer-cells includes)))
      (write-file (string-append stem ".h")
                  (lambda (out)
                    (emit-config-h out layer-count (+ max-col 1) (+ max-row 1)))))))

(main)
