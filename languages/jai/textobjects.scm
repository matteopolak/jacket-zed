; Text objects for Zed's vim mode.

(declaration name: (_) value: (procedure)) @function.around

(procedure_body
  (block
    "{"
    (_)* @function.inside
    "}"))

(declaration
  name: (_)
  value: (struct
    (block
      "{"
      (_)* @class.inside
      "}"))) @class.around

(declaration
  name: (_)
  value: (enum
    "{"
    (_)* @class.inside
    "}")) @class.around

(comment)+ @comment.around
(block_comment) @comment.around

(parameters
  (parameter) @parameter.inside) @parameter.around
