require('../common/markdown-options');
const markdown = require('../vendor/tree-sitter-markdown/tree-sitter-markdown-inline/grammar');
const shared = require('../common/notist');
// Each upstream inline context (including emphasis and link labels) accepts
// Notist constructs. Code spans and link destinations remain opaque.
const contexts = {};
for (const link of ['', '_no_link']) {
  for (const delimiter of ['', '_no_star', '_no_underscore', '_no_tilde']) {
    contexts[`_inline_element${delimiter}${link}`] = ($, previous) =>
      choice($.call, $.interpolation, $.reference, $.import_declaration, $.markup_for_expression, $._annotation_chain, $._word_with_at, $.math, previous);
  }
}
// Document, block and inline annotations share the same five surface forms.
// The scanner decides which markers are valid at a given Markdown boundary.
const annotationValue = $ => field('value', choice(
  $.struct_body, prec.dynamic(2, $.struct_literal), prec.dynamic(2, $.annotation_call), $.path,
));
module.exports = grammar(markdown, {
  name: 'notist_markdown_inline',
  extras: ($, previous) => [...previous, $.comment],
  externals: ($, previous) => [...previous,
    $.identifier, $.string, $.boolean,
    $._call_start, $._body_open, $._body_close,
    $.comment, $._annotation_start, $._module_annotation_start, $._chained_annotation_start,
    $.markdown_block_content, $.markdown_inline_content, $.math,
    $._import_start, $._path_dot, $._arguments_open, $._comptime_open,
    $._comptime_close, $._or_operator, $._and_operator, $._equality_operator,
    $._compare_operator, $._sum_operator, $._product_operator,
    $.path_literal, $._for_start, $._import_end, $._code_trivia, $._word_with_at,
  ],
  conflicts: ($, previous) => [...previous, [$.dict], [$.array], [$.arguments], [$.annotation, $.struct_literal], [$._chained_annotation, $.struct_literal], ...require('../common/code-conflicts')($)],
  rules: {
    ...Object.fromEntries(Object.entries(shared).filter(([name]) => name !== '_whitespace')),
    ...require('../common/code'),
    ...contexts,
    _annotation_chain: $ => prec.right(seq($.annotation, repeat(alias($._chained_annotation, $.annotation)))),
    annotation: $ => seq(
      choice(alias($._annotation_start, '@'), alias($._module_annotation_start, '@!')),
      annotationValue($),
    ),
    _chained_annotation: $ => seq(alias($._chained_annotation_start, '@'), annotationValue($)),
    annotation_call: $ => seq(field('type', $.path), field('arguments', $.arguments)),
    // The scanner never emits _code_trivia. Its presence in valid_symbols
    // distinguishes code gaps from Markdown, where comment is also an extra.
    _trivia: $ => choice($._whitespace_ge_2, / /, $._newline_token, $._code_trivia),
    content_block: $ => seq(alias($._body_open, '['),
      optional(choice($.markdown_block_content, $.markdown_inline_content)),
      alias($._body_close, ']')),
  },
});
