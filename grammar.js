/** Notist's `.not` code module grammar. Content literals `[...]` use Markdown
 * flank classification and inject `notist_markdown` / `notist_markdown_inline`. */
/// <reference types="tree-sitter-cli/dsl" />
module.exports = grammar({
  name: 'notist',
  extras: $ => [$.comment],
  externals: $ => [
    $._newline, $.identifier, $.fn_keyword, $.string, $.boolean, $._text,
    $._heading_marker, $._list_marker, $._divider,
    $._strong_open, $._strong_close, $._emphasis_open, $._emphasis_close,
    $._strike_open, $._strike_close,
    $._call_start, $._body_open, $._body_close,
    $._wiki_open, $._link_target, $._wiki_pipe, $._wiki_close,
    $._link_open, $._embed_start, $._link_label_close, $._link_destination,
    $._raw_inline, $._raw_fence_start, $._raw_content, $._raw_fence_end, $._math,
    $.comment, $._table_start, $._table_row, $._table_delimiter,
    $._annotation_start, $._module_annotation_start, $._chained_annotation_start,
    $._import_start, $._path_dot, $._arguments_open, $._comptime_open,
    $._comptime_close, $._or_operator, $._and_operator, $._equality_operator,
    $._compare_operator, $._sum_operator, $._product_operator,
    $.path_literal, $._for_start,
    $.markdown_block_content, $.markdown_inline_content,
  ],
  conflicts: $ => [
    [$.dict], [$.array], [$.arguments], [$.parameters], [$.comptime_parameters],
    [$.tuple_struct_fields], [$.named_struct_fields], [$.tuple_field], [$.named_field],
    [$.type], [$.parameter], [$.comptime_parameter],
    ...require('./common/code-conflicts')($),
  ],
  rules: {
    source_file: $ => optional($.module),
    ...Object.fromEntries(Object.entries(require('./common/notist')).filter(([name]) => name !== 'import_declaration')),
    ...require('./common/code'),
    content_block: $ => seq(
      alias($._body_open, '['),
      optional(choice($.markdown_block_content, $.markdown_inline_content)),
      alias($._body_close, ']'),
    ),
    module: $ => repeat1(choice($._trivia, $.struct_declaration, $.function_declaration, $.code_import)),
    code_import: $ => seq(
      'import', repeat($._trivia), field('source', $.string), repeat($._trivia),
      optional(seq($._import_selection, repeat($._trivia))), ';',
    ),
    struct_declaration: $ => seq(
      'struct', repeat($._trivia),
      field('name', $.identifier), repeat($._trivia),
      choice(
        ';',
        seq(field('fields', $.tuple_struct_fields), repeat($._trivia), ';'),
        field('fields', $.named_struct_fields),
      ),
    ),
    tuple_struct_fields: $ => seq(
      '(', repeat($._trivia),
      optional(seq(
        $.tuple_field,
        repeat(seq(repeat($._trivia), ',', repeat($._trivia), $.tuple_field)),
        repeat($._trivia), optional(','), repeat($._trivia),
      )),
      ')',
    ),
    tuple_field: $ => seq(
      field('type', $.type),
      optional(seq(repeat($._trivia), '=', repeat($._trivia), field('default', $._expression))),
    ),
    named_struct_fields: $ => seq(
      '{', repeat($._trivia),
      optional(seq(
        $.named_field,
        repeat(seq(repeat($._trivia), ',', repeat($._trivia), $.named_field)),
        repeat($._trivia), optional(','), repeat($._trivia),
      )),
      '}',
    ),
    named_field: $ => seq(
      field('name', $.identifier), repeat($._trivia), ':', repeat($._trivia), field('type', $.type),
      optional(seq(repeat($._trivia), '=', repeat($._trivia), field('default', $._expression))),
    ),
    function_declaration: $ => seq(
      $.fn_keyword, repeat($._trivia),
      field('name', $.path), repeat($._trivia),
      optional(seq(field('comptime', $.comptime_parameters), repeat($._trivia))),
      optional(seq(field('parameters', $.parameters), repeat($._trivia))),
      optional(seq(field('default_slot', $.default_slot), repeat($._trivia))),
      '->', repeat($._trivia), field('return_type', $.type),
      repeat($._trivia),
      optional(seq(field('constraint', $.where_clause), repeat($._trivia))),
      choice(';', field('body', $.block_expression)),
    ),
    default_slot: $ => seq(
      alias($._body_open, '['), repeat($._trivia),
      $.parameter, repeat($._trivia),
      alias($._body_close, ']'),
    ),
    where_clause: $ => seq('where', repeat($._trivia), field('condition', $._expression)),
    comptime_parameters: $ => seq(
      '<', repeat($._trivia),
      optional(seq(
        alias($.comptime_parameter, $.parameter),
        repeat(seq(repeat($._trivia), ',', repeat($._trivia), alias($.comptime_parameter, $.parameter))),
        repeat($._trivia), optional(','), repeat($._trivia),
      )),
      '>',
    ),
    comptime_parameter: $ => seq(
      field('name', $.identifier),
      optional(seq(repeat($._trivia), ':', repeat($._trivia), field('type', $.type))),
      optional(seq(repeat($._trivia), '=', repeat($._trivia), field('default', $.type))),
    ),
    parameters: $ => seq(
      '(', repeat($._trivia),
      optional(seq($.parameter, repeat(seq(repeat($._trivia), ',', repeat($._trivia), $.parameter)), repeat($._trivia), optional(','), repeat($._trivia))),
      ')',
    ),
    parameter: $ => seq(
      field('name', $.identifier),
      optional(seq(repeat($._trivia), ':', repeat($._trivia), field('type', $.type))),
      optional(seq(repeat($._trivia), '=', repeat($._trivia), field('default', $._expression))),
    ),
    type: $ => choice(
      seq(
        $.fn_keyword, repeat($._trivia),
        '(', repeat($._trivia),
        optional(seq($.type, repeat(seq(repeat($._trivia), ',', repeat($._trivia), $.type)), repeat($._trivia), optional(','), repeat($._trivia))),
        ')', repeat($._trivia), '->', repeat($._trivia), $.type,
      ),
      seq(
        field('name', $.path),
        optional(seq(
          repeat($._trivia), '<', repeat($._trivia),
          $.type, repeat(seq(repeat($._trivia), ',', repeat($._trivia), $.type)),
          repeat($._trivia), optional(','), repeat($._trivia), '>',
        )),
      ),
    ),
  },
});
