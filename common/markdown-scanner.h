// Include the shared Notist literal scanner under the names selected by the
// owning Markdown scanner. Its private state/helpers do not collide upstream.
#define NOTIST_MARKDOWN_HOST
#define NOTIST_SCANNER_STORAGE static inline
#define Scanner NotistScanner
#include "../src/scanner.c"
#undef Scanner
#undef NOTIST_SCANNER_STORAGE
#undef NOTIST_MARKDOWN_HOST
#undef tree_sitter_notist_external_scanner_create
#undef tree_sitter_notist_external_scanner_destroy
#undef tree_sitter_notist_external_scanner_serialize
#undef tree_sitter_notist_external_scanner_deserialize
#undef tree_sitter_notist_external_scanner_scan

// Notist's Markdown frontend accepts ASCII Ident(.Ident)* in attribute
// headers. Calls and dictionary keys have their own identifier rules.
static bool annotation_ident_start(int32_t c) {
  return c == '_' || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}
static bool annotation_path(TSLexer *l) {
  for (;;) {
    if (!annotation_ident_start(l->lookahead)) return false;
    do {
      advance_notist(l);
    } while (annotation_ident_start(l->lookahead) ||
             (l->lookahead >= '0' && l->lookahead <= '9'));
    if (l->lookahead != '.') return true;
    advance_notist(l);
  }
}

enum AnnotationForm {
  INVALID_ANNOTATION, UNIT_ANNOTATION, SPACED_UNIT_ANNOTATION, DELIMITED_ANNOTATION,
};

// The marker is already consumed. An opening '(' must touch the path.
// Spaces before '{' belong to the annotation, but separate a unit from text.
static enum AnnotationForm scan_annotation_tail(TSLexer *l, bool multiline) {
  if (l->lookahead != '{') {
    if (!annotation_path(l)) return INVALID_ANNOTATION;
    if (l->lookahead == '(') {
      return balanced(l, '(', ')', multiline) ? DELIMITED_ANNOTATION : INVALID_ANNOTATION;
    }
    bool spaced = false;
    while (l->lookahead == ' ' || l->lookahead == '\t') {
      advance_notist(l);
      spaced = true;
    }
    if (l->lookahead != '{') return spaced ? SPACED_UNIT_ANNOTATION : UNIT_ANNOTATION;
  }
  return balanced(l, '{', '}', multiline) ? DELIMITED_ANNOTATION : INVALID_ANNOTATION;
}

// Probe a standalone Notist construct after its initial # or @. No token end
// is changed on a failed probe; the Markdown lexer can take the same source.
static inline bool notist_md_construct_tail(TSLexer *l, int32_t marker) {
  if (marker == '@') {
    for (;;) {
      if (l->lookahead == '!') advance_notist(l);
      if (scan_annotation_tail(l, true) == INVALID_ANNOTATION) return false;
      while (l->lookahead == ' ' || l->lookahead == '\t') advance_notist(l);
      if (l->lookahead == '@') {
        advance_notist(l);
        continue;
      }
      if (l->lookahead == '#') {
        advance_notist(l);
        return notist_md_construct_tail(l, '#');
      }
      return l->eof(l) || newline(l->lookahead);
    }
  }
  if (l->lookahead == '(') {
    return balanced(l, '(', ')', true);
  }
  bool args = false;
  {
    bool is_import = false, is_for = false;
    if (!call_path_info(l, &is_import, &is_for)) return false;
    if (is_import && space(l->lookahead)) {
      while (l->lookahead == ' ' || l->lookahead == '\t') advance_notist(l);
      if (l->lookahead != '"' || !string_tail(l, 0)) return false;
      while (l->lookahead == ' ' || l->lookahead == '\t') advance_notist(l);
      if (l->lookahead == 'a') {
        advance_notist(l);
        if (l->lookahead != 's') return false;
        advance_notist(l);
        if (!space(l->lookahead)) return false;
        while (l->lookahead == ' ' || l->lookahead == '\t') advance_notist(l);
        if (!call_path(l)) return false;
        while (l->lookahead == ' ' || l->lookahead == '\t') advance_notist(l);
      }
      if (l->lookahead == ':') {
        // Imports occupy a physical line; header parsing validates members.
        while (!l->eof(l) && !newline(l->lookahead) && l->lookahead != ';') {
          if (l->lookahead == '/') { advance_notist(l); scan_comment(l); }
          else advance_notist(l);
        }
      }
      if (l->lookahead == ';') advance_notist(l);
      return true;
    }
    if (is_for && space(l->lookahead)) {
      // The inline grammar parses the Code subject and body. Shield strings,
      // comments and argument groups while finding a multiline content body.
      while (!l->eof(l) && l->lookahead != '[' && l->lookahead != '{') {
        if (l->lookahead == '"') string_tail(l, 0);
        else if (l->lookahead == '(') { if (!balanced(l, '(', ')', true)) return false; }
        else if (l->lookahead == '/') { advance_notist(l); scan_comment(l); }
        else advance_notist(l);
      }
      if (l->lookahead == '{') return balanced(l, '{', '}', true);
    }
    if (l->lookahead == '<') {
      if (!balanced(l, '<', '>', true)) return false;
      args = true;
    }
    if (l->lookahead == '(') {
      if (!balanced(l, '(', ')', true)) return false;
      args = true;
    }
  }
  if (l->lookahead == '[') {
    advance_notist(l);
    bool block = false;
    if (!notist_md_body(l, false, &block)) return false;
    advance_notist(l);
    return true;
  }
  return args;
}
