; Highlights for Jai. Capture names are the ones Zed themes style.

(comment) @comment
(block_comment) @comment

; Literals
(string) @string
(string_content) @string
(escape_sequence) @string.escape
(char_literal) @string
(here_string) @string
(here_tag) @label
(here_tag_end) @label
(number) @number
(boolean) @boolean
(null) @constant.builtin
(uninitialized) @constant.builtin
(context) @variable.special

; Names
(identifier) @variable
(scope_identifier (identifier) @variable.special)

(declaration
  name: (identifier) @constant
  "::")

(declaration
  name: (identifier) @function
  value: (procedure))

(declaration
  name: (identifier) @type
  value: [(struct) (enum)])

(parameter name: (identifier) @variable.parameter)
(parameter (identifier) @variable.parameter)

; A call is the callee followed by its arguments.
((identifier) @function
  .
  (arguments))
((member name: (identifier) @function)
  .
  (arguments))

(member name: (identifier) @property)
(inferred_member (identifier) @constant)
(field_initializer name: (identifier) @property)
(call_argument name: (identifier) @variable.parameter)
(union_tag (identifier) @property)

(enum_item (identifier) @constant)

; Types
(declaration type: (identifier) @type)
(parameter type: (identifier) @type)
(return_value (identifier) @type)
(array_type_prefix (identifier) @type)
(polymorphic_type (identifier) @type)

((identifier) @type.builtin
  (#match? @type.builtin "^(bool|int|float|float16|float32|float64|float128|string|void|s8|s16|s32|s64|s128|u8|u16|u32|u64|u128|Type|Any|Code)$"))

((identifier) @variable.special
  (#match? @variable.special "^(it|it_index)$"))

((identifier) @function.builtin
  (#match? @function.builtin "^(size_of|type_of|code_of|type_info|initializer_of|is_constant|align_of|offset_of)$"))

; Keywords
[
  "if" "ifx" "then" "else" "case"
  "for" "while" "break" "continue" "return" "remove"
  "defer" "push_context" "using"
] @keyword

(keyword) @keyword

[
  "struct" "union" "enum" "enum_flags" "interface"
] @keyword

(inline_keyword) @keyword

["cast" "xx"] @keyword.operator
(cast_flag) @keyword

(directive) @keyword.directive

[
  "#if" "#ifx" "#import" "#load" "#run" "#insert" "#code" "#assert" "#char" "#string"
  "#asm" "#through" "#complete" "#specified" "#module_parameters" "#scope_file" "#scope_module"
  "#scope_export" "#add_context" "#placeholder" "#scope_bind" "#place" "#overlay"
  "#foreign_library" "#foreign_system_library" "#library" "#system_library" "#poke_name"
 
  "#exists" "#scope_ident" "#scope_parent" "#scope_make" "#must" "#discard" "#modify"
] @keyword.directive

(dereference) @operator
(flag) @attribute
(procedure_flag) @attribute
(struct_flag) @attribute
(declaration_flag) @attribute
(declaration_modifier) @attribute
(check_flag) @attribute

(note) @attribute

; Operators and punctuation
(operator) @operator
(operator_name) @operator

[
  "::" ":=" ":" "=" "->" "=>" ".." "`" "$" "$$"
  "+=" "-=" "*=" "/=" "%=" "&=" "|=" "^=" "<<=" ">>=" "<<<=" ">>>=" "&&=" "||="
] @operator

[ ";" "," "." ",," ] @punctuation.delimiter

[ "(" ")" "[" "]" "{" "}" ".{" ".[" ] @punctuation.bracket
