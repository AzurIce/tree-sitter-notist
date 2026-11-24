(comment) @comment
(string) @string
(number) @number
(boolean) @constant.builtin
(fn_keyword) @keyword
["import" "as" "let" "if" "else" "match" "where"] @keyword
["for" "in"] @keyword
(identifier) @variable
((identifier) @variable.builtin (#eq? @variable.builtin "self"))
(function_declaration name: (path (identifier) @function))
(function_declaration name: (path (identifier) @type (identifier) @function))
(parameter name: (identifier) @variable.parameter)
(type name: (path) @type)
(dict_entry key: (_) @property)
(named_argument name: (_) @variable.parameter)
(invoke_expression function: (path) @function.call)
(for_expression binding: (identifier) @variable.parameter)
(member_expression member: (identifier) @property)
(invoke_expression function: (member_expression member: (identifier) @function.call))
(import_member name: (identifier) @variable)
(import_member alias: (identifier) @variable)
(binary_expression operator: _ @operator)
(unary_expression operator: _ @operator)
["(" ")" "[" "]" "<" ">" "{" "}"] @punctuation.bracket
[";" "," ":" "."] @punctuation.delimiter
["->" "=>" "=" "-"] @operator
