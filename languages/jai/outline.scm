; Declarations of procedures, types and constants

(declaration
  name: (identifier) @name
  value: (procedure)) @item

(declaration
  name: (identifier) @name
  value: (struct)) @item

(declaration
  name: (identifier) @name
  value: (enum)) @item

(declaration
  name: (identifier) @name
  (constant_colon)) @item

(enum_item (identifier) @name) @item
