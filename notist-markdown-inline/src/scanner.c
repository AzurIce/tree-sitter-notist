#define tree_sitter_notist_external_scanner_create notist_md_inline_literal_create
#define tree_sitter_notist_external_scanner_destroy notist_md_inline_literal_destroy
#define tree_sitter_notist_external_scanner_serialize notist_md_inline_literal_serialize
#define tree_sitter_notist_external_scanner_deserialize notist_md_inline_literal_deserialize
#define tree_sitter_notist_external_scanner_scan notist_md_inline_literal_scan
#include "../../common/markdown-scanner.h"

#define MARKDOWN_INLINE_SCANNER_STORAGE static
#define tree_sitter_markdown_inline_external_scanner_create notist_md_inline_upstream_create
#define tree_sitter_markdown_inline_external_scanner_destroy notist_md_inline_upstream_destroy
#define tree_sitter_markdown_inline_external_scanner_serialize notist_md_inline_upstream_serialize
#define tree_sitter_markdown_inline_external_scanner_deserialize notist_md_inline_upstream_deserialize
#define tree_sitter_markdown_inline_external_scanner_scan notist_md_inline_upstream_scan
#include "../../vendor/tree-sitter-markdown/tree-sitter-markdown-inline/src/scanner.c"

// The first fifteen external symbols belong to the pinned upstream grammar.
enum MarkdownToken {
  MD_IDENTIFIER = 15, MD_STRING, MD_BOOLEAN, MD_CALL_START,
  MD_BODY_OPEN, MD_BODY_CLOSE, MD_COMMENT, MD_ANNOTATION_START,
  MD_MODULE_ANNOTATION_START, MD_CHAINED_ANNOTATION_START, MD_BLOCK_CONTENT, MD_INLINE_CONTENT, MD_MATH, MD_IMPORT_START,
  MD_PATH_DOT, MD_ARGUMENTS_OPEN, MD_COMPTIME_OPEN,
  MD_COMPTIME_CLOSE, MD_OR_OPERATOR, MD_AND_OPERATOR, MD_EQUALITY_OPERATOR,
  MD_COMPARE_OPERATOR, MD_SUM_OPERATOR, MD_PRODUCT_OPERATOR,
  MD_PATH_LITERAL, MD_FOR_START, MD_IMPORT_END, MD_CODE_TRIVIA, MD_WORD_WITH_AT,
};

// Match one Markdown word, leaving escapes, emphasis and punctuation to
// Markdown. Split ASCII digits as in _word so failed probes stay linear.
static bool prose_char(int32_t c) {
  return c > 127 || (c && !space(c) && !is_punctuation((char)c));
}

static bool literal_at(TSLexer *l) {
  advance_notist(l);
  l->mark_end(l);
  l->result_symbol = MD_WORD_WITH_AT;
  return true;
}

// External scanners cannot look behind '@'. Consume a word-attached '@'
// as prose before the annotation scanner sees it, including in CJK text.
static bool word_with_at(TSLexer *l) {
  bool digits = l->lookahead >= '0' && l->lookahead <= '9';
  int32_t last;
  do {
    last = l->lookahead;
    advance_notist(l);
  } while (l->lookahead == '_' || (prose_char(l->lookahead) &&
           digits == (l->lookahead >= '0' && l->lookahead <= '9')));
  // A trailing '_' may close emphasis. Let Markdown recognize it first.
  if (last == '_' && !digits) return false;
  return l->lookahead == '@' && (ident_start(last) || IN_RANGES(last, number_ranges)) &&
         literal_at(l);
}

typedef struct {
  void *markdown;
  void *notist;
  bool at_after_underscore;
  bool block_annotation;
} CombinedScanner;
void *tree_sitter_notist_markdown_inline_external_scanner_create(void) {
  CombinedScanner *s = calloc(1, sizeof(*s));
  s->markdown = notist_md_inline_upstream_create();
  s->notist = notist_md_inline_literal_create();
  return s;
}
void tree_sitter_notist_markdown_inline_external_scanner_destroy(void *p) {
  CombinedScanner *s = p;
  notist_md_inline_upstream_destroy(s->markdown);
  notist_md_inline_literal_destroy(s->notist);
  free(s);
}
unsigned tree_sitter_notist_markdown_inline_external_scanner_serialize(void *p, char *buffer) {
  CombinedScanner *s = p;
  unsigned length = notist_md_inline_literal_serialize(s->notist, buffer + 3);
  buffer[0] = (char)length;
  buffer[1] = s->at_after_underscore;
  buffer[2] = s->block_annotation;
  return 3 + length + notist_md_inline_upstream_serialize(s->markdown, buffer + 3 + length);
}
void tree_sitter_notist_markdown_inline_external_scanner_deserialize(void *p, const char *buffer, unsigned length) {
  CombinedScanner *s = p;
  unsigned notist_length = length ? (uint8_t)buffer[0] : 0;
  s->at_after_underscore = false;
  s->block_annotation = false;
  if (length < notist_length + 3) {
    notist_md_inline_literal_deserialize(s->notist, NULL, 0);
    notist_md_inline_upstream_deserialize(s->markdown, NULL, 0);
    return;
  }
  s->at_after_underscore = buffer[1] != 0;
  s->block_annotation = buffer[2] != 0;
  notist_md_inline_literal_deserialize(s->notist, buffer + 3, notist_length);
  notist_md_inline_upstream_deserialize(s->markdown, buffer + 3 + notist_length, length - 3 - notist_length);
}

// A bare inline unit needs an adjacent target. Probe a chain just far
// enough to distinguish @Wide@Tag(1) from a run of prose mentions.
static bool annotation_has_target(TSLexer *l, bool block) {
  for (;;) {
    enum AnnotationForm form = scan_annotation_tail(l, block);
    if (form == INVALID_ANNOTATION) return false;
    if (form == DELIMITED_ANNOTATION) return true;
    if (form == UNIT_ANNOTATION) {
      int32_t next = l->lookahead;
      if (next == '*' || next == '~' || next == '`' || next == '[' || next == '$' || next == '#') return true;
      if (next == '@') {
        advance_notist(l);
        continue;
      }
    }
    return block && (l->eof(l) || newline(l->lookahead) || l->lookahead == '#' || l->lookahead == '@');
  }
}

static bool scan_annotation(CombinedScanner *s, TSLexer *l, const bool *valid) {
  bool line_start = l->get_column(l) == 0;
  // A standalone Markdown block can include up to three leading spaces.
  if (line_start) {
    for (unsigned i = 0; i < 3 && l->lookahead == ' '; i++) l->advance(l, true);
  }
  if (l->lookahead != '@') return false;
  advance_notist(l);
  bool document = l->lookahead == '!';
  if (document) {
    if (!line_start || !valid[MD_MODULE_ANNOTATION_START]) return false;
    advance_notist(l);
  }
  l->mark_end(l);
  bool chained = valid[MD_CHAINED_ANNOTATION_START] && !document;
  bool block = line_start || (chained && s->block_annotation);
  if (!annotation_has_target(l, block)) return false;
  s->block_annotation = block && !document;
  l->result_symbol = document ? MD_MODULE_ANNOTATION_START :
    (chained ? MD_CHAINED_ANNOTATION_START : MD_ANNOTATION_START);
  return true;
}

bool tree_sitter_notist_markdown_inline_external_scanner_scan(void *p, TSLexer *l, const bool *valid) {
  CombinedScanner *s = p;
  bool attached = s->at_after_underscore;
  s->at_after_underscore = false;
  // Upstream's sentinel marks recovery. Let it close its own branches.
  if (valid[ERROR] || valid[TRIGGER_ERROR]) return notist_md_inline_upstream_scan(s->markdown, l, valid);
  if (attached && valid[MD_WORD_WITH_AT] && l->lookahead == '@') return literal_at(l);
  if ((valid[MD_BLOCK_CONTENT] || valid[MD_INLINE_CONTENT]) && l->lookahead != ']' && !l->eof(l)) {
    bool block = false;
    notist_md_body(l, true, &block);
    l->result_symbol = block ? MD_BLOCK_CONTENT : MD_INLINE_CONTENT;
    return true;
  }
  if (valid[MD_IMPORT_END]) {
    if (l->lookahead == ';') {
      advance_notist(l);
      l->mark_end(l);
      l->result_symbol = MD_IMPORT_END;
      return true;
    }
    if (l->eof(l) || newline(l->lookahead)) {
      l->mark_end(l);
      l->result_symbol = MD_IMPORT_END;
      return true;
    }
  }
  if ((valid[MD_ANNOTATION_START] || valid[MD_MODULE_ANNOTATION_START] || valid[MD_CHAINED_ANNOTATION_START]) &&
      (l->lookahead == '@' || (l->lookahead == ' ' && valid[LAST_TOKEN_WHITESPACE]))) {
    return scan_annotation(s, l, valid);
  }
  bool symbols[TOKEN_COUNT] = {false};
  const enum Token original[] = {IDENTIFIER, STRING, BOOLEAN, CALL_START,
    BODY_OPEN, BODY_CLOSE, COMMENT};
  for (unsigned i = 0; i < sizeof(original) / sizeof(original[0]); i++) symbols[original[i]] = valid[MD_IDENTIFIER + i];
  symbols[MATH] = valid[MD_MATH];
  symbols[IMPORT_START] = valid[MD_IMPORT_START];
  symbols[PATH_DOT] = valid[MD_PATH_DOT];
  symbols[ARGUMENTS_OPEN] = valid[MD_ARGUMENTS_OPEN];
  symbols[COMPTIME_OPEN] = valid[MD_COMPTIME_OPEN];
  for (unsigned i = 0; i < 7; i++) symbols[COMPTIME_CLOSE + i] = valid[MD_COMPTIME_CLOSE + i];
  symbols[PATH_LITERAL] = valid[MD_PATH_LITERAL];
  symbols[FOR_START] = valid[MD_FOR_START];
  bool literal = (valid[MD_IDENTIFIER] || valid[MD_STRING] || valid[MD_BOOLEAN] || valid[MD_PATH_LITERAL]) && ident_start(l->lookahead);
  bool custom = literal || (valid[MD_STRING] && l->lookahead == '"') ||
    valid[MD_OR_OPERATOR] || valid[MD_AND_OPERATOR] || valid[MD_EQUALITY_OPERATOR] ||
    valid[MD_COMPARE_OPERATOR] || valid[MD_SUM_OPERATOR] || valid[MD_PRODUCT_OPERATOR] ||
    (valid[MD_COMPTIME_CLOSE] && l->lookahead == '>') ||
    (valid[MD_PATH_DOT] && l->lookahead == '.') ||
    (valid[MD_ARGUMENTS_OPEN] && l->lookahead == '(') ||
    (valid[MD_COMPTIME_OPEN] && l->lookahead == '<') ||
    ((valid[MD_CALL_START] || valid[MD_FOR_START]) && l->lookahead == '#') ||
    (valid[MD_BODY_OPEN] && l->lookahead == '[') ||
    (valid[MD_BODY_CLOSE] && l->lookahead == ']') ||
    // Imports have their own spacing rules around the path and import end.
    // The shared scanner already handles comments before infix operators.
    (valid[MD_COMMENT] && l->lookahead == '/' &&
     (valid[MD_CODE_TRIVIA] || valid[MD_STRING] || valid[MD_IMPORT_END])) ||
    (valid[MD_MATH] && l->lookahead == '$');
  if (custom) {
    if (!notist_md_inline_literal_scan(s->notist, l, symbols)) return false;
    if (l->result_symbol == MATH) l->result_symbol = MD_MATH;
    else if (l->result_symbol == IMPORT_START) l->result_symbol = MD_IMPORT_START;
    else if (l->result_symbol == PATH_DOT) l->result_symbol = MD_PATH_DOT;
    else if (l->result_symbol == ARGUMENTS_OPEN) l->result_symbol = MD_ARGUMENTS_OPEN;
    else if (l->result_symbol == COMPTIME_OPEN) l->result_symbol = MD_COMPTIME_OPEN;
    else if (l->result_symbol == PATH_LITERAL) l->result_symbol = MD_PATH_LITERAL;
    else if (l->result_symbol == FOR_START) l->result_symbol = MD_FOR_START;
    else if (l->result_symbol >= COMPTIME_CLOSE && l->result_symbol <= PRODUCT_OPERATOR)
      l->result_symbol = MD_COMPTIME_CLOSE + l->result_symbol - COMPTIME_CLOSE;
    else for (unsigned i = 0; i < sizeof(original) / sizeof(original[0]); i++) {
      if (l->result_symbol == original[i]) { l->result_symbol = MD_IDENTIFIER + i; break; }
    }
    return true;
  }
  if (valid[MD_WORD_WITH_AT] && prose_char(l->lookahead)) return word_with_at(l);
  bool underscore = l->lookahead == '_';
  bool matched = notist_md_inline_upstream_scan(s->markdown, l, valid);
  if (underscore && l->lookahead == '@') {
    // Preserve the delimiter token and consume the attached '@' on the next scan.
    if (!matched && valid[MD_WORD_WITH_AT]) return literal_at(l);
    s->at_after_underscore = matched;
  }
  return matched;
}
