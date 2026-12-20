; Special identifiers
;--------------------

((identifier) @variable.builtin
 (#match? @variable.builtin "^(pi)$")
 (#is-not? local))

((identifier) @function.builtin
 (#eq? @function.builtin "print")
 (#is-not? local))

; Function definitions
;---------------------

(let
  (identifier) @function (fn))

; Function and calls
;-------------------

(call
  function: (identifier) @function)

; (call
;   (member_expression
;     property: (property_identifier) @function.method))

; Variables
;----------

(identifier) @variable

; Patterns
;---------

(wildcard) @variable.builtin

; Properties
;-----------

(property_identifier) @property

; Literals
;---------

[
  (bool)
  (null)
] @constant.builtin

(string) @string

(number) @number

; Comments
;---------

(line_comment) @comment
(block_comment) @comment

; Tokens
;-------

[
  ";"
  "."
  ","
] @punctuation.delimiter

[
  "-"
  "+"
  "*"
  "**"
  "/"
  "%"
  "<"
  "<="
  "="
  "=="
  "!="
  ">"
  ">="
  "<<"
  ">>"
  ">>>"
  "=>"
] @operator

[
  "("
  ")"
  "["
  "]"
  "{"
  "}"
] @punctuation.bracket

[
  "and"
  "asm"
  "break"
  (continue)
  "else"
  "enum"
  "for"
  "fn"
  "if"
  "impl"
  "in"
  "let"
  "loop"
  "match"
  "not"
  "or"
  "pub"
  "return"
  "struct"
  "trait"
  "use"
] @keyword
