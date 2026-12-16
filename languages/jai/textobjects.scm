; Text objects for Zed's vim mode.

(declaration
  value: (procedure
    body: (block
      "{"
      (_)* @function.inside
      "}"))) @function.around

(declaration
  value: (struct
    "{"
    (_)* @class.inside
    "}")) @class.around

(declaration
  value: (enum
    "{"
    (_)* @class.inside
    "}")) @class.around

(comment)+ @comment.around
(block_comment) @comment.around

(parameters
  (parameter) @parameter.inside) @parameter.around
