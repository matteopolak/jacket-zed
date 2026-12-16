; Here-strings whose terminator names a language are highlighted as that language
; (`#string SQL` ... `SQL`), as jailsp and the VS Code grammar do.

((here_string
   tag: (here_tag) @_tag
   (string_content) @injection.content)
 (#match? @_tag "^(?i:sql)$")
 (#set! injection.language "sql"))

((here_string
   tag: (here_tag) @_tag
   (string_content) @injection.content)
 (#match? @_tag "^(?i:json)$")
 (#set! injection.language "json"))

((here_string
   tag: (here_tag) @_tag
   (string_content) @injection.content)
 (#match? @_tag "^(?i:html)$")
 (#set! injection.language "html"))

((here_string
   tag: (here_tag) @_tag
   (string_content) @injection.content)
 (#match? @_tag "^(?i:css)$")
 (#set! injection.language "css"))

((here_string
   tag: (here_tag) @_tag
   (string_content) @injection.content)
 (#match? @_tag "^(?i:js|javascript)$")
 (#set! injection.language "javascript"))

((here_string
   tag: (here_tag) @_tag
   (string_content) @injection.content)
 (#match? @_tag "^(?i:ts|typescript)$")
 (#set! injection.language "typescript"))

((here_string
   tag: (here_tag) @_tag
   (string_content) @injection.content)
 (#match? @_tag "^(?i:py|python)$")
 (#set! injection.language "python"))

((here_string
   tag: (here_tag) @_tag
   (string_content) @injection.content)
 (#match? @_tag "^(?i:sh|bash|shell)$")
 (#set! injection.language "bash"))

((here_string
   tag: (here_tag) @_tag
   (string_content) @injection.content)
 (#match? @_tag "^(?i:c|cpp|objc)$")
 (#set! injection.language "c"))

((here_string
   tag: (here_tag) @_tag
   (string_content) @injection.content)
 (#match? @_tag "^(?i:rs|rust)$")
 (#set! injection.language "rust"))

((here_string
   tag: (here_tag) @_tag
   (string_content) @injection.content)
 (#match? @_tag "^(?i:xml)$")
 (#set! injection.language "xml"))

((here_string
   tag: (here_tag) @_tag
   (string_content) @injection.content)
 (#match? @_tag "^(?i:yaml|yml)$")
 (#set! injection.language "yaml"))

((here_string
   tag: (here_tag) @_tag
   (string_content) @injection.content)
 (#match? @_tag "^(?i:toml)$")
 (#set! injection.language "toml"))

((here_string
   tag: (here_tag) @_tag
   (string_content) @injection.content)
 (#match? @_tag "^(?i:md|markdown)$")
 (#set! injection.language "markdown"))

((here_string
   tag: (here_tag) @_tag
   (string_content) @injection.content)
 (#match? @_tag "^(?i:lua)$")
 (#set! injection.language "lua"))

((here_string
   tag: (here_tag) @_tag
   (string_content) @injection.content)
 (#match? @_tag "^(?i:jai)$")
 (#set! injection.language "jai"))
