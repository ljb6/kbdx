(define kbdx-built-in-alias-patterns
  (list
    (list "key-name" "(KEY key-name)")
    (list "MO layer" "(MOMENT layer)")
    (list "TO layer" "(TOGGLE layer)")))

(define kbdx-key-names
  '(NONE
    A B C D E F G H I J K L M N O P Q R S T U V W X Y Z
    0 1 2 3 4 5 6 7 8 9
    ENTER ESCAPE BACKSPACE TAB SPACE
    MINUS EQUAL LEFT_BRACKET RIGHT_BRACKET BACKSLASH NONUS_HASH
    SEMICOLON QUOTE GRAVE COMMA PERIOD SLASH
    F1 F2 F3 F4 F5 F6 F7 F8 F9 F10 F11 F12
    INSERT HOME PAGE_UP DELETE END PAGE_DOWN
    RIGHT LEFT DOWN UP
    VOL_UP VOL_DOWN VOLUME_UP VOLUME_DOWN))

(define kbdx-built-in-aliases
  (list
    (list "<spaces only>" '(EMPTY))
    (list "EMPTY" '(EMPTY))
    (list "-" '(KEY MINUS))
    (list "=" '(KEY EQUAL))
    (list "/" '(KEY SLASH))
    (list "\\" '(KEY BACKSLASH))
    (list "[" '(KEY LEFT_BRACKET))
    (list "]" '(KEY RIGHT_BRACKET))
    (list ";" '(KEY SEMICOLON))
    (list "'" '(KEY QUOTE))
    (list "," '(KEY COMMA))
    (list "." '(KEY PERIOD))
    (list "`" '(KEY GRAVE))))

(define kbdx-modifier-names
  '(CTRL SHIFT ALT SUPER RIGHT_ALT))

(define *kbdx-runtime-aliases* '())
(define *kbdx-runtime-alias-groups* '())

(define kbdx-alias-groups
  (list
    (list
      'short
      "(kbdx aliases short)"
      "Compact ASCII aliases for common keys."
      (list
        (list "SPC" '(KEY SPACE))
        (list "BSL" '(KEY BACKSLASH))
        (list "QUO" '(KEY QUOTE))
        (list "PGU" '(KEY PAGE_UP))
        (list "PGD" '(KEY PAGE_DOWN))))
    (list
      'navigation
      "(kbdx aliases navigation)"
      "Unicode navigation aliases."
      (list
        (list "←" '(KEY LEFT))
        (list "→" '(KEY RIGHT))
        (list "↑" '(KEY UP))
        (list "↓" '(KEY DOWN))
        (list "⇞" '(KEY PAGE_UP))
        (list "⇟" '(KEY PAGE_DOWN))
        (list "⇱" '(KEY HOME))
        (list "⇲" '(KEY END))))
    (list
      'symbols
      "(kbdx aliases symbols)"
      "Keyboard symbol aliases for common keys and modifiers."
      (list
        (list "⎋" '(KEY ESCAPE))
        (list "⌫" '(KEY BACKSPACE))
        (list "⌦" '(KEY DELETE))
        (list "↵" '(KEY ENTER))
        (list "⎵" '(KEY SPACE))
        (list "⇥" '(KEY TAB))
        (list "⌃" '(MOD CTRL))
        (list "⇧" '(MOD SHIFT))
        (list "⌥" '(MOD ALT))
        (list "⌘" '(MOD SUPER))
        (list "⎇" '(MOD RIGHT_ALT))))))

(define (kbdx-alias-group-ref name)
  (let loop ((xs kbdx-alias-groups))
    (cond
      ((null? xs) #f)
      ((eq? name (car (car xs))) (car xs))
      (else (loop (cdr xs))))))

(define (kbdx-catalog-clear-runtime-aliases!)
  (set! *kbdx-runtime-aliases* '())
  (set! *kbdx-runtime-alias-groups* '()))

(define (kbdx-catalog-register-alias! label binding)
  (let loop ((xs *kbdx-runtime-aliases*) (out '()))
    (cond
      ((null? xs)
       (set! *kbdx-runtime-aliases*
             (reverse (cons (list label binding) out))))
      ((string=? label (car (car xs)))
       (set! *kbdx-runtime-aliases*
             (append (reverse out) (cons (list label binding) (cdr xs)))))
      (else
       (loop (cdr xs) (cons (car xs) out))))))

(define (kbdx-catalog-register-alias-group! name)
  (let loop ((xs *kbdx-runtime-alias-groups*) (out '()))
    (cond
      ((null? xs)
       (set! *kbdx-runtime-alias-groups*
             (reverse (cons name out))))
      ((eq? name (car xs))
       (set! *kbdx-runtime-alias-groups*
             (append (reverse out) xs)))
      (else
       (loop (cdr xs) (cons (car xs) out))))))

(define (kbdx-catalog-runtime-aliases)
  *kbdx-runtime-aliases*)

(define (kbdx-catalog-runtime-alias-groups)
  *kbdx-runtime-alias-groups*)
