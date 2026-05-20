(define kbdx-km-size 128)
(define *kbdx-layer-handlers* '())
(define *kbdx-keyboard-definition* #f)

(define-syntax keyboard
  (syntax-rules ()
    ((_ form ...)
     (kbdx-register-keyboard! (list 'keyboard (kbdx-keyboard-form form) ...)))))

(define-syntax kbdx-keyboard-form
  (syntax-rules (include layer)
    ((_ (include header))
     (list 'include header))
    ((_ (layer name entry ...))
     '(layer name entry ...))
    ((_ (parser name layout))
     (parser 'name layout))))

(define (die . xs)
  (for-each (lambda (x) (display x (current-error-port))) xs)
  (newline (current-error-port))
  (exit 1))

(define (ensure-list x what)
  (unless (pair? x)
    (die what ": expected list, got: " x))
  x)

(define (ensure-symbol x what)
  (unless (symbol? x)
    (die what ": expected symbol, got: " x))
  x)

(define (ensure-int x what)
  (unless (and (integer? x) (>= x 0))
    (die what ": expected non-negative integer, got: " x))
  x)

(define (read-one path)
  (call-with-input-file path
    (lambda (in)
      (let ((x (read in)))
        (when (eof-object? x) (die "empty input: " path))
        x))))

(define (write-file path thunk)
  (when (file-exists? path) (delete-file path))
  (call-with-output-file path (lambda (out) (thunk out))))

(define (string-prefix? pre s)
  (let ((n (string-length pre)))
    (and (>= (string-length s) n) (string=? (substring s 0 n) pre))))

(define (string-suffix? suf s)
  (let ((n (string-length suf))
        (m (string-length s)))
    (and (>= m n) (string=? (substring s (- m n) m) suf))))

(define (string-last-index s ch)
  (let loop ((i (- (string-length s) 1)))
    (cond
      ((< i 0) #f)
      ((char=? (string-ref s i) ch) i)
      (else (loop (- i 1))))))

(define (path-basename s)
  (let ((slash (string-last-index s #\/)))
    (if slash
        (substring s (+ slash 1) (string-length s))
        s)))

(define (strip-extension s ext)
  (let* ((n (string-length s))
         (m (string-length ext)))
    (if (and (>= n m)
             (string=? (substring s (- n m) n) ext))
        (substring s 0 (- n m))
        s)))

(define (ascii-upper s)
  (list->string
    (map char-upcase (string->list s))))

(define (rewrite-key-token s)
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
    ((string=? (ascii-upper s) "VOLUME_UP") "VOL_UP")
    ((string=? (ascii-upper s) "VOLUME_DOWN") "VOL_DOWN")
    (else #f)))

(define (canonical-keycode x)
  (cond
    ((symbol? x)
     (let* ((s (symbol->string x))
            (s2 (or (rewrite-key-token s) s)))
       (when (string-prefix? "KEY_" s2)
         (die "invalid key token: " x " (use bare key names inside (KEY ...))"))
       (string->symbol (string-append "KEY_" (ascii-upper s2)))))
    ((integer? x)
     (if (and (>= x 0) (<= x 9))
         (string->symbol (string-append "KEY_" (number->string x)))
         (die "unsupported numeric key token: " x)))
    (else (die "invalid key token: " x))))

(define (canonical-mod x)
  (let ((sym (ensure-symbol x "MOD")))
    (cond
      ((eq? sym 'RIGHT_ALT) 'MOD_RALT)
      ((memq sym '(CTRL SHIFT ALT SUPER))
       (string->symbol (string-append "MOD_" (symbol->string sym))))
      (else
        (die "invalid modifier: " sym
             " (expected one of CTRL SHIFT ALT SUPER RIGHT_ALT)")))))

(define (kidx col row)
  (let ((c (ensure-int col "col"))
        (r (ensure-int row "row")))
    (when (or (> c 15) (> r 7)) (die "kidx out of range: (" c "," r ")"))
    (+ (* r 16) c)))

(define (binding-none? b)
  (or (eq? b '_)
      (and (pair? b)
           (memq (car b) '(EMPTY NONE)))))

(define (kbdx-register-keyboard! definition)
  (set! *kbdx-keyboard-definition* definition))

(define (kbdx-register-layer-handler! tag proc)
  (set! *kbdx-layer-handlers*
        (cons (cons tag proc)
              (let loop ((xs *kbdx-layer-handlers*))
                (cond
                  ((null? xs) '())
                  ((eq? (caar xs) tag) (loop (cdr xs)))
                  (else (cons (car xs) (loop (cdr xs)))))))))

(define (kbdx-find-layer-handler tag)
  (let loop ((xs *kbdx-layer-handlers*))
    (cond
      ((null? xs) #f)
      ((eq? (caar xs) tag) (cdar xs))
      (else (loop (cdr xs))))))

(define (binding->c b)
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
    ((and (pair? b) (eq? (car b) 'L_MO))
     (string-append "L(momentary, " (number->string (ensure-int (cadr b) "L_MO layer")) ")"))
    ((and (pair? b) (eq? (car b) 'L_TOG))
     (string-append "L(toggle, " (number->string (ensure-int (cadr b) "L_TOG layer")) ")"))
    (else (die "unsupported binding: " b))))

(define (ensure-layer-name x what)
  (unless (or (symbol? x) (and (integer? x) (>= x 0)))
    (die what ": expected symbol or non-negative integer, got: " x))
  x)

(define (layer-name=? a b)
  (cond
    ((and (symbol? a) (symbol? b)) (eq? a b))
    ((and (integer? a) (integer? b)) (= a b))
    (else #f)))

(define (layer-name->string name)
  (cond
    ((symbol? name) (symbol->string name))
    ((integer? name) (number->string name))
    (else (die "invalid layer name: " name))))

(define (layer-form? x)
  (and (pair? x) (eq? (car x) 'layer) (>= (length x) 2)))

(define (template-layer-form? x)
  (and (pair? x) (eq? (car x) 'template-layer) (= (length x) 6)))

(define (lookup-layer-index layer-map name what)
  (let ((needle (ensure-layer-name name what)))
    (let loop ((xs layer-map))
      (cond
        ((null? xs) (die what ": unknown layer: " name))
        ((layer-name=? (caar xs) needle) (cdar xs))
        (else (loop (cdr xs)))))))

(define (normalize-binding binding layer-map)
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
    ((and (pair? binding) (eq? (car binding) 'L_MO))
     (list 'MOMENT
           (lookup-layer-index layer-map (cadr binding) "L_MO layer")))
    ((and (pair? binding) (eq? (car binding) 'L_TOG))
     (list 'TOGGLE
           (lookup-layer-index layer-map (cadr binding) "L_TOG layer")))
    (else binding)))

(define (layer-set! layer-used layer-cells l col row binding)
  (unless (binding-none? binding)
    (let* ((idx (kidx col row))
           (used (vector-ref layer-used l))
           (cells (vector-ref layer-cells l)))
      (if (vector-ref used idx)
          (die "overlap in layer " (number->string l) " at (" (number->string col) "," (number->string row) ")")
          (begin
            (vector-set! used idx #t)
            (vector-set! cells idx binding))))))

(define (kbdx-ascii-alnum? ch)
  (or (and (char>=? ch #\A) (char<=? ch #\Z))
      (and (char>=? ch #\a) (char<=? ch #\z))
      (and (char>=? ch #\0) (char<=? ch #\9))))

(define (kbdx-space-trim s)
  (let ((n (string-length s)))
    (let left ((i 0))
      (if (or (= i n) (not (char=? (string-ref s i) #\space)))
          (let right ((j (- n 1)))
            (if (< j i)
                ""
                (if (char=? (string-ref s j) #\space)
                    (right (- j 1))
                    (substring s i (+ j 1)))))
          (left (+ i 1))))))

(define (kbdx-char-member? ch xs)
  (cond
    ((null? xs) #f)
    ((char=? ch (car xs)) #t)
    (else (kbdx-char-member? ch (cdr xs)))))

(define (kbdx-string-contains-char-from? s chars)
  (let ((n (string-length s)))
    (let loop ((i 0))
      (cond
        ((= i n) #f)
        ((kbdx-char-member? (string-ref s i) chars) #t)
        (else (loop (+ i 1)))))))

(define (kbdx-add-char-set ch xs)
  (if (kbdx-char-member? ch xs) xs (cons ch xs)))

(define (kbdx-layout-char-width ch)
  (if (or (char=? ch #\\) (char=? ch #\"))
      2
      1))

(define (kbdx-expand-layout-string s)
  (let ((n (string-length s)))
    (let loop ((i 0) (pos 0) (entries '()))
      (if (= i n)
          (list pos (reverse entries))
          (let* ((ch (string-ref s i))
                 (width (kbdx-layout-char-width ch))
                 (entry (list ch pos (+ pos width))))
            (loop (+ i 1) (+ pos width) (cons entry entries)))))))

(define (kbdx-parse-layout-template template)
  (let ((n (string-length template))
        (mask (make-vector (string-length template) #f)))
    (let loop ((i 0) (spans '()) (stones '()))
      (cond
        ((= i n)
         (list template (reverse spans) mask stones))
        ((kbdx-ascii-alnum? (string-ref template i))
         (let scan ((j (+ i 1)))
           (if (and (< j n) (kbdx-ascii-alnum? (string-ref template j)))
               (scan (+ j 1))
               (let ((slot (string->symbol (substring template i j))))
                 (let fill ((k i))
                   (when (< k j)
                     (vector-set! mask k slot)
                     (fill (+ k 1))))
                 (loop j (cons (list slot i j) spans) stones)))))
        (else
         (loop (+ i 1)
               spans
               (if (char=? (string-ref template i) #\space)
                   stones
                   (kbdx-add-char-set (string-ref template i) stones))))))))

(define (kbdx-layout-template-source parsed) (car parsed))
(define (kbdx-layout-template-spans parsed) (cadr parsed))
(define (kbdx-layout-template-mask parsed) (caddr parsed))
(define (kbdx-layout-template-stones parsed) (cadddr parsed))

(define (kbdx-template-collect-slot-aliases template layout what)
  (let* ((parsed (kbdx-parse-layout-template template))
         (source (kbdx-layout-template-source parsed))
         (mask (kbdx-layout-template-mask parsed))
         (spans (kbdx-layout-template-spans parsed))
         (stones (kbdx-layout-template-stones parsed))
         (n (string-length source))
         (expanded (kbdx-expand-layout-string layout))
         (m (car expanded))
         (entries (cadr expanded))
         (entry-by-pos (make-vector n #f)))
    (unless (= n m)
      (die what ": layout visual width does not match template width: " n " vs " m))
    (for-each
      (lambda (entry)
        (let fill ((i (cadr entry)))
          (when (< i (caddr entry))
            (vector-set! entry-by-pos i entry)
            (fill (+ i 1)))))
      entries)
    (let loop-stones ((i 0))
      (when (< i n)
        (unless (vector-ref mask i)
          (let ((entry (vector-ref entry-by-pos i)))
            (unless (and entry
                         (= (cadr entry) i)
                         (= (caddr entry) (+ i 1))
                         (char=? (car entry) (string-ref source i)))
            (die what ": layout does not match template stone at offset "
                 i ": expected " (string-ref source i)
                   ", got " (if entry (car entry) #\space)))))
        (loop-stones (+ i 1))))
    (let ((slots '()))
      (define (slot-get key)
        (let loop ((xs slots))
          (cond
            ((null? xs) #f)
            ((eq? (caar xs) key) (car xs))
            (else (loop (cdr xs))))))
      (define (slot-put! key alias)
        (let ((entry (slot-get key)))
          (cond
            ((not entry)
             (set! slots (cons (cons key alias) slots)))
            ((string=? (cdr entry) alias) #t)
            (else
             (die what ": conflicting aliases for slot " key ": "
                  (cdr entry) " vs " alias)))))
      (for-each
        (lambda (span)
          (let* ((slot (car span))
                 (start (cadr span))
                 (end (caddr span))
                 (raw-alias
                   (list->string
                     (let collect ((xs entries) (out '()))
                       (cond
                         ((null? xs) (reverse out))
                         ((and (>= (cadar xs) start) (<= (caddar xs) end))
                          (collect (cdr xs) (cons (caar xs) out)))
                         ((or (<= (caddar xs) start) (>= (cadar xs) end))
                          (collect (cdr xs) out))
                         (else
                          (die what ": escaped character crosses slot boundary for "
                               slot))))))
                 (alias (kbdx-space-trim raw-alias)))
            (unless (string=? alias "")
              (when (kbdx-string-contains-char-from? alias stones)
                (die what ": slot " slot
                     " contains a non-space template stone in alias: " alias))
              (slot-put! slot alias))))
        spans)
      slots)))

(define (kbdx-template-collect-slot-bindings/string template layout alias->binding what)
  (let ((aliases (kbdx-template-collect-slot-aliases template layout what)))
    (let loop ((xs aliases) (out '()))
      (if (null? xs)
          (reverse out)
          (let ((binding (alias->binding (cdar xs))))
            (loop (cdr xs)
                  (if (binding-none? binding)
                      out
                      (cons (cons (caar xs) binding) out))))))))

(define (kbdx-split-words s)
  (let ((n (string-length s)))
    (let loop ((i 0) (start #f) (out '()))
      (cond
        ((= i n)
         (reverse
           (if start
               (cons (substring s start i) out)
               out)))
        ((char-whitespace? (string-ref s i))
         (loop (+ i 1) #f
               (if start
                   (cons (substring s start i) out)
                   out)))
        (start (loop (+ i 1) start out))
        (else (loop (+ i 1) i out))))))

(define (kbdx-string->layer-name s)
  (let ((n (string->number s)))
    (if (and (integer? n) (>= n 0) (string=? s (number->string n)))
        n
        (string->symbol s))))

(define (kbdx-default-alias->binding alias)
  (let ((s (kbdx-space-trim alias)))
    (cond
      ((or (string=? s "")
           (string-ci=? s "EMPTY"))
       '(EMPTY))
      (else
        (let ((words (kbdx-split-words s)))
          (cond
            ((and (= (length words) 2) (string-ci=? (car words) "MO"))
             (list 'MOMENT (kbdx-string->layer-name (cadr words))))
            ((and (= (length words) 2) (string-ci=? (car words) "TO"))
             (list 'TOGGLE (kbdx-string->layer-name (cadr words))))
            (else
              (list 'KEY (string->symbol s)))))))))

(define (kbdx-validate-slot-map template slot-map what)
  (let ((spans (kbdx-layout-template-spans (kbdx-parse-layout-template template))))
    (define (slot-exists? slot)
      (let loop ((xs spans))
        (cond
          ((null? xs) #f)
          ((eq? (caar xs) slot) #t)
          (else (loop (cdr xs))))))
    (for-each
      (lambda (entry)
        (ensure-list entry what)
        (unless (= (length entry) 3)
          (die what ": slot map entry must be (SLOT COL ROW), got: " entry))
        (let ((slot (ensure-symbol (car entry) (string-append what " slot"))))
          (unless (slot-exists? slot)
            (die what ": slot map references unknown template slot: " slot))
          (ensure-int (cadr entry) (string-append what " col"))
          (ensure-int (caddr entry) (string-append what " row"))))
      slot-map)))

(define (layout-parser template slot-map . maybe-alias->binding)
  (unless (string? template)
    (die "layout-parser: template must be a string"))
  (let ((alias->binding
          (if (null? maybe-alias->binding)
              kbdx-default-alias->binding
              (car maybe-alias->binding))))
    (kbdx-parse-layout-template template)
    (kbdx-validate-slot-map template slot-map "layout-parser")
    (lambda (name layout)
      (ensure-layer-name name "layout parser layer name")
      (unless (string? layout)
        (die "layout parser layer layout must be a string, got: " layout))
      (list 'template-layer name template slot-map alias->binding layout))))

(define (kbdx-register-template-layer-handler! tag template slot-map alias->binding)
  (kbdx-register-layer-handler!
    tag
    (lambda (layer-used layer-cells names layer-map lf)
      (ensure-list lf (symbol->string tag))
      (unless (and (= (length lf) 3) (string? (caddr lf)))
        (die "(" tag " NAME LAYOUT-STRING) expected, got: " lf))
      (let* ((what (symbol->string tag))
             (name-sym (ensure-layer-name (cadr lf) (string-append what " name")))
             (l (lookup-layer-index layer-map name-sym (string-append what " name")))
             (layout (caddr lf))
             (slot-bindings
               (if (string=? (kbdx-space-trim layout) "")
                   '()
                   (kbdx-template-collect-slot-bindings/string
                     template
                     layout
                     (lambda (alias)
                       (normalize-binding (alias->binding alias) layer-map))
                     what))))
        (vector-set! names l (layer-name->string name-sym))
        (kbdx-apply-slot-bindings!
          layer-used
          layer-cells
          l
          slot-map
          slot-bindings
          what)))))

(define (kbdx-template-collect-slot-bindings template-rows user-rows datum->binding what)
  (unless (= (length template-rows) (length user-rows))
    (die what ": template row count does not match layout row count: "
         (length template-rows) " vs " (length user-rows)))
  (let ((slots '()))
    (define (slot-get key)
      (let loop ((xs slots))
        (cond
          ((null? xs) #f)
          ((eq? (caar xs) key) (car xs))
          (else (loop (cdr xs))))))
    (define (slot-put! key binding)
      (let ((entry (slot-get key)))
        (cond
          ((not entry)
           (set! slots (cons (cons key binding) slots)))
          ((equal? (cdr entry) binding) #t)
          (else
           (die what ": conflicting bindings for slot " key ": "
                (cdr entry) " vs " binding)))))
    (let loop-rows ((trs template-rows) (urs user-rows))
      (when (pair? trs)
        (let ((tr (car trs))
              (ur (car urs)))
          (unless (= (length tr) (length ur))
            (die what ": template row cell count does not match layout row cell count: "
                 (length tr) " vs " (length ur) " in " ur))
          (let loop-cells ((ts tr) (us ur))
            (when (pair? ts)
              (let ((slot (car ts)))
                (unless (or (binding-none? slot) (symbol? slot))
                  (die what ": template slot must be '_' or a symbol, got: " slot))
                (unless (binding-none? slot)
                  (let ((binding (datum->binding (car us))))
                    (unless (binding-none? binding)
                      (slot-put! slot binding))))
                (loop-cells (cdr ts) (cdr us)))))
          (loop-rows (cdr trs) (cdr urs)))))
    slots))

(define (kbdx-apply-slot-bindings! layer-used layer-cells l slot-map slot-bindings what)
  (for-each
    (lambda (entry)
      (ensure-list entry what)
      (unless (= (length entry) 3)
        (die what ": slot map entry must be (SLOT COL ROW), got: " entry))
      (let* ((slot (ensure-symbol (car entry) (string-append what " slot")))
             (col (ensure-int (cadr entry) (string-append what " col")))
             (row (ensure-int (caddr entry) (string-append what " row")))
             (binding-entry
              (let loop ((xs slot-bindings))
                (cond
                  ((null? xs) #f)
                  ((eq? (caar xs) slot) (car xs))
                  (else (loop (cdr xs)))))))
        (when binding-entry
          (layer-set! layer-used layer-cells l col row (cdr binding-entry)))))
    slot-map))

(define (apply-layer-form! layer-used layer-cells names layer-map lf)
  (ensure-list lf "layer")
  (let* ((name-sym (ensure-layer-name (cadr lf) "layer name"))
         (l (lookup-layer-index layer-map name-sym "layer name"))
         (bindings (cddr lf)))
    (vector-set! names l (layer-name->string name-sym))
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

(define (apply-template-layer-form! layer-used layer-cells names layer-map lf)
  (let* ((name-sym (ensure-layer-name (cadr lf) "template layer name"))
         (template (caddr lf))
         (slot-map (cadddr lf))
         (alias->binding (car (cddddr lf)))
         (layout (cadr (cddddr lf)))
         (l (lookup-layer-index layer-map name-sym "template layer name"))
         (slot-bindings
           (if (string=? (kbdx-space-trim layout) "")
               '()
               (kbdx-template-collect-slot-bindings/string
                 template
                 layout
                 (lambda (alias)
                   (normalize-binding (alias->binding alias) layer-map))
                 "template-layer"))))
    (vector-set! names l (layer-name->string name-sym))
    (kbdx-apply-slot-bindings!
      layer-used
      layer-cells
      l
      slot-map
      slot-bindings
      "template-layer")))

(define (keyboard-form? x)
  (and (pair? x) (eq? (car x) 'keyboard)))

(define (parse-keyboard form)
  (unless (keyboard-form? form)
    (die "expected top-level (keyboard ...), got: " form))
  (let* ((xs (cdr form))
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
          ((template-layer-form? x) (set! layer-forms (cons x layer-forms)))
          ((and (pair? x)
                (symbol? (car x))
                (kbdx-find-layer-handler (car x)))
           (set! layer-forms (cons x layer-forms)))
          (else
            (die "unsupported top-level keyboard form: " x))))
      xs)

    (let* ((ordered-layer-forms (reverse layer-forms))
           (layer-names
             (map (lambda (lf) (ensure-layer-name (cadr lf) "layer name"))
                  ordered-layer-forms))
           (_ (let loop ((seen '()) (rest layer-names))
                (unless (null? rest)
                  (when (let exists? ((xs seen))
                          (cond
                            ((null? xs) #f)
                            ((layer-name=? (car rest) (car xs)) #t)
                            (else (exists? (cdr xs)))))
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

      (for-each
        (lambda (lf)
          (let ((handler (and (pair? lf) (kbdx-find-layer-handler (car lf)))))
            (if handler
                (handler layer-used layer-cells names layer-map lf)
                (if (template-layer-form? lf)
                    (apply-template-layer-form! layer-used layer-cells names layer-map lf)
                    (apply-layer-form! layer-used layer-cells names layer-map lf)))))
        ordered-layer-forms)

      (list layer-count names layer-used layer-cells (reverse includes)))))

(define (emit-keymap-c out names layer-used layer-cells includes)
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
  (display "#pragma once\n\n" out)
  (display "#define KEYMAP_LAYERS " out) (display (number->string layer-count) out) (newline out)
  (display "#define KB_COLS " out) (display (number->string cols) out) (newline out)
  (display "#define KB_ROWS " out) (display (number->string rows) out) (newline out))

(define (load-keyboard-definition path)
  (set! *kbdx-keyboard-definition* #f)
  (kbdx-catalog-clear-runtime-aliases!)
  (load path)
  (unless *kbdx-keyboard-definition*
    (die "input did not evaluate a (keyboard ...) form: " path))
  *kbdx-keyboard-definition*)

(define (generate-keyboard input output output-config)
  (let* ((parsed (parse-keyboard (load-keyboard-definition input)))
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
    (when output
      (write-file output
                  (lambda (out)
                    (emit-keymap-c out names layer-used layer-cells includes))))
    (when output-config
      (write-file output-config
                  (lambda (out)
                    (emit-config-h out layer-count (+ max-col 1) (+ max-row 1)))))))

(define (kbdgen-print-binding-forms)
  (display "Binding forms:\n")
  (display "  (EMPTY) or _             no binding\n")
  (display "  (KEY key-name)           key press/release\n")
  (display "  (MOD modifier-name)      modifier press/release\n")
  (display "  (TOGGLE layer-name)      toggle layer\n")
  (display "  (MOMENT layer-name)      activate layer while held\n")
  (display "  (ACT function-name arg)  custom firmware action\n"))

(define (kbdgen-print-symbol-list title xs)
  (display title)
  (display ":\n")
  (let loop ((rest xs) (col 0))
    (cond
      ((null? rest)
       (when (> col 0) (newline)))
      ((= col 0)
       (display "  ")
       (write (car rest))
       (loop (cdr rest) 1))
      ((>= col 8)
       (newline)
       (display "  ")
       (write (car rest))
       (loop (cdr rest) 1))
      (else
       (display " ")
       (write (car rest))
       (loop (cdr rest) (+ col 1))))))

(define (kbdgen-print-key-names)
  (kbdgen-print-symbol-list "Key names for (KEY key-name)" kbdx-key-names))

(define (kbdgen-print-modifier-names)
  (kbdgen-print-symbol-list
    "Modifier names for (MOD modifier-name)"
    kbdx-modifier-names))

(define (kbdgen-print-user-defined-binding-arguments)
  (display "User-defined binding arguments:\n")
  (display "  layer-name: defined by layer names in the keyboard file\n")
  (display "  function-name: defined by C action functions visible to the keymap\n"))

(define (kbdgen-print-built-in-alias-patterns)
  (display "Built-in alias patterns:\n")
  (for-each
    (lambda (entry)
      (display "  ")
      (display (car entry))
      (display " -> ")
      (display (cadr entry))
      (newline))
    kbdx-built-in-alias-patterns))

(define (kbdgen-print-built-in-aliases)
  (display "Built-in aliases:\n")
  (for-each
    (lambda (entry)
      (display "  ")
      (display (car entry))
      (display " -> ")
      (write (cadr entry))
      (newline))
    kbdx-built-in-aliases))

(define (kbdgen-print-alias-groups)
  (display "Optional alias groups:\n")
  (for-each
    (lambda (group)
      (display "  ")
      (display (cadr group))
      (display "\n    ")
      (display (caddr group))
      (newline)
      (for-each
        (lambda (entry)
          (display "    ")
          (display (car entry))
          (display " -> ")
          (write (cadr entry))
          (newline))
        (list-ref group 3)))
    kbdx-alias-groups)
  (display "\nACT aliases are keyboard-specific; define them in the keyboard file.\n"))

(define (kbdgen-print-runtime-aliases)
  (let ((aliases (kbdx-catalog-runtime-aliases)))
    (unless (null? aliases)
      (display "Aliases defined by input file:\n")
      (for-each
        (lambda (entry)
          (display "  ")
          (display (car entry))
          (display " -> ")
          (write (cadr entry))
          (newline))
        aliases))))

(define (kbdgen-print-runtime-alias-groups)
  (let ((groups (kbdx-catalog-runtime-alias-groups)))
    (unless (null? groups)
      (display "Alias groups imported by input file:\n")
      (for-each
        (lambda (name)
          (let ((group (kbdx-alias-group-ref name)))
            (display "  ")
            (if group
                (display (cadr group))
                (write name))
            (newline)))
        groups))))

(define (kbdgen-list-aliases)
  (kbdgen-print-built-in-aliases)
  (newline)
  (kbdgen-print-built-in-alias-patterns)
  (newline)
  (kbdgen-print-alias-groups)
  (let ((groups (kbdx-catalog-runtime-alias-groups))
        (aliases (kbdx-catalog-runtime-aliases)))
    (unless (and (null? groups) (null? aliases))
      (newline)
      (kbdgen-print-runtime-alias-groups)
      (unless (or (null? groups) (null? aliases))
        (newline))
      (kbdgen-print-runtime-aliases))))

(define (kbdgen-list-all)
  (kbdgen-list-bindings)
  (kbdgen-list-aliases))

(define (kbdgen-list-bindings)
  (kbdgen-print-binding-forms)
  (newline)
  (kbdgen-print-key-names)
  (newline)
  (kbdgen-print-modifier-names)
  (newline)
  (kbdgen-print-user-defined-binding-arguments)
  (newline))

(define (kbdgen-print-help)
  (display "Usage:\n")
  (display "  kbdgen INPUT.kbd\n")
  (display "  kbdgen --input INPUT.kbd [--output KEYMAP.c] [--output-config CONFIG.h]\n")
  (display "  kbdgen [INPUT.kbd] --list\n")
  (display "  kbdgen [INPUT.kbd] --list-bindings\n")
  (display "  kbdgen [INPUT.kbd] --list-aliases\n")
  (display "  kbdgen --list-keys\n")
  (display "  kbdgen --list-modifiers\n")
  (newline)
  (display "Options:\n")
  (display "  --input PATH          keyboard definition file\n")
  (display "  --output PATH         generated keymap C output\n")
  (display "  --output-keymap PATH  alias for --output\n")
  (display "  --output-config PATH  generated config header output\n")
  (display "  --list               list bindings and aliases\n")
  (display "  --list-bindings      list binding forms, key names, and modifier names\n")
  (display "  --list-aliases       list built-in, optional, and input-defined aliases\n")
  (display "  --list-keys          list key-name values for (KEY key-name)\n")
  (display "  --list-modifiers     list modifier-name values for (MOD modifier-name)\n")
  (display "  --help               show this help\n")
  (newline)
  (display "When INPUT.kbd is provided with a list option, kbdgen loads it first so\n")
  (display "imported alias groups and input-defined aliases are included.\n"))

(define (kbdgen-main)
  (let ((args (cdr (command-line)))
        (input #f)
        (positional-input? #f)
        (output #f)
        (output-config #f)
        (list-mode #f))
    (let loop ((xs args))
      (cond
        ((null? xs) 'done)
        ((or (string=? (car xs) "--help")
             (string=? (car xs) "-h"))
         (set! list-mode 'help)
         (loop (cdr xs)))
        ((string=? (car xs) "--list")
         (set! list-mode 'all)
         (loop (cdr xs)))
        ((string=? (car xs) "--list-bindings")
         (set! list-mode 'bindings)
         (loop (cdr xs)))
        ((string=? (car xs) "--list-keys")
         (set! list-mode 'keys)
         (loop (cdr xs)))
        ((string=? (car xs) "--list-modifiers")
         (set! list-mode 'modifiers)
         (loop (cdr xs)))
        ((string=? (car xs) "--list-aliases")
         (set! list-mode 'aliases)
         (loop (cdr xs)))
        ((and (string=? (car xs) "--input") (pair? (cdr xs)))
         (set! input (cadr xs))
         (loop (cddr xs)))
        ((and (string=? (car xs) "--output") (pair? (cdr xs)))
         (set! output (cadr xs))
         (loop (cddr xs)))
        ((and (string=? (car xs) "--output-keymap") (pair? (cdr xs)))
         (set! output (cadr xs))
         (loop (cddr xs)))
        ((and (string=? (car xs) "--output-config") (pair? (cdr xs)))
         (set! output-config (cadr xs))
         (loop (cddr xs)))
        ((string-prefix? "--" (car xs))
         (die "unknown/invalid args: " xs))
        ((not input)
         (set! input (car xs))
         (set! positional-input? #t)
         (loop (cdr xs)))
        (else
         (die "unexpected positional argument: " (car xs)))))
    (when input
      (unless (string-suffix? ".kbd" input)
        (die "expected .kbd input, got: " input)))
    (when (and positional-input? (not list-mode) (not output) (not output-config))
      (let ((stem (strip-extension (path-basename input) ".kbd")))
        (set! output (string-append stem ".c"))
        (set! output-config (string-append stem ".h"))))
    (when list-mode
      (when input
        (load-keyboard-definition input))
      (cond
        ((eq? list-mode 'help) (kbdgen-print-help))
        ((eq? list-mode 'all) (kbdgen-list-all))
        ((eq? list-mode 'bindings) (kbdgen-list-bindings))
        ((eq? list-mode 'keys) (kbdgen-print-key-names))
        ((eq? list-mode 'modifiers) (kbdgen-print-modifier-names))
        ((eq? list-mode 'aliases) (kbdgen-list-aliases))
        (else (die "unknown list mode: " list-mode)))
      (exit 0))
    (unless input
      (die "missing --input"))
    (unless (or output output-config)
      (die "nothing to do: provide output path(s)"))
    (generate-keyboard input output output-config)))
