// External scanner for the Jai grammar. It reads what a regular expression cannot:
//   - block comments, which nest;
//   - numbers, which need to look ahead (`1..2` is a range, `1.5` a float, `1.foo` a member);
//   - here-strings (`#string,cr TAG` ... `TAG`), whose terminator is chosen by the file;
//   - where a statement ends without a `;` (see `auto_end` below).
// The only state is the here-string terminator.
#include "tree_sitter/parser.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

enum Token {
  BLOCK_COMMENT,
  NUMBER,
  HERE_TAG,
  HERE_BODY,
  HERE_END,
  AUTO_END,
  HEADER_PAREN,
  RETURN_PAREN,
  CALL_OPEN,
  ARRAY_TYPE_OPEN,
  NOTE,
  INDEX_OPEN,
  STRING_CONTENT,
  ADJACENT_PAREN,
  INLINE_KEYWORD,
  ERROR_SENTINEL,
};

#define TAG_MAX 255

typedef struct {
  uint8_t length;
  char tag[TAG_MAX];
} Scanner;

void *tree_sitter_jai_external_scanner_create(void) {
  Scanner *scanner = (Scanner *)__builtin_calloc(1, sizeof(Scanner));
  return scanner;
}

void tree_sitter_jai_external_scanner_destroy(void *payload) { __builtin_free(payload); }

unsigned tree_sitter_jai_external_scanner_serialize(void *payload, char *buffer) {
  Scanner *scanner = (Scanner *)payload;
  buffer[0] = (char)scanner->length;
  memcpy(buffer + 1, scanner->tag, scanner->length);
  return 1u + scanner->length;
}

void tree_sitter_jai_external_scanner_deserialize(void *payload, const char *buffer, unsigned length) {
  Scanner *scanner = (Scanner *)payload;
  scanner->length = 0;
  if (length == 0) return;
  scanner->length = (uint8_t)buffer[0];
  if (scanner->length > length - 1) scanner->length = (uint8_t)(length - 1);
  memcpy(scanner->tag, buffer + 1, scanner->length);
}

static inline void advance(TSLexer *lexer) { lexer->advance(lexer, false); }
static inline void skip(TSLexer *lexer) { lexer->advance(lexer, true); }

static bool is_space(int32_t c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\f' || c == '\v'; }
static bool is_digit(int32_t c) { return c >= '0' && c <= '9'; }
static bool is_hex(int32_t c) { return is_digit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); }
static bool is_ident_start(int32_t c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c >= 0x80;
}
static bool is_ident_char(int32_t c) { return is_ident_start(c) || is_digit(c); }

// After `/*`: reads up to the matching `*/`. An unterminated comment runs to the end of the file.
static void finish_block_comment(TSLexer *lexer) {
  unsigned depth = 1;
  while (depth > 0 && !lexer->eof(lexer)) {
    if (lexer->lookahead == '/') {
      advance(lexer);
      if (lexer->lookahead == '*') {
        advance(lexer);
        depth++;
      }
    } else if (lexer->lookahead == '*') {
      advance(lexer);
      if (lexer->lookahead == '/') {
        advance(lexer);
        depth--;
      }
    } else {
      advance(lexer);
    }
  }
}

// `1`, `1_000`, `0xFF`, `0b101`, `0h3F800000`, `1.5`, `1.`, `.5`, `1e9`, `2.5e-3`. A `.` after the
// digits belongs to the number unless another `.` or a letter follows (`1..2`, `1.foo`).
static bool scan_number(TSLexer *lexer) {
  lexer->result_symbol = NUMBER;
  if (lexer->lookahead == '.') {
    advance(lexer);
    if (!is_digit(lexer->lookahead)) return false;
  } else if (lexer->lookahead == '0') {
    advance(lexer);
    int32_t c = lexer->lookahead;
    if (c == 'x' || c == 'X' || c == 'h' || c == 'H') {
      advance(lexer);
      while (is_hex(lexer->lookahead) || lexer->lookahead == '_') advance(lexer);
      lexer->mark_end(lexer);
      return true;
    }
    if (c == 'b' || c == 'B') {
      advance(lexer);
      while (lexer->lookahead == '0' || lexer->lookahead == '1' || lexer->lookahead == '_') advance(lexer);
      lexer->mark_end(lexer);
      return true;
    }
  }
  while (is_digit(lexer->lookahead) || lexer->lookahead == '_') advance(lexer);
  lexer->mark_end(lexer);
  if (lexer->lookahead == '.') {
    advance(lexer);
    if (lexer->lookahead != '.' && !is_ident_start(lexer->lookahead)) {
      while (is_digit(lexer->lookahead) || lexer->lookahead == '_') advance(lexer);
      lexer->mark_end(lexer);
    } else if (lexer->lookahead == 'e' || lexer->lookahead == 'E') {
      // `1.e5` is left alone: the letter starts a member name.
      return true;
    } else {
      return true;
    }
  }
  if (lexer->lookahead == 'e' || lexer->lookahead == 'E') {
    advance(lexer);
    if (lexer->lookahead == '+' || lexer->lookahead == '-') advance(lexer);
    if (is_digit(lexer->lookahead)) {
      while (is_digit(lexer->lookahead) || lexer->lookahead == '_') advance(lexer);
      lexer->mark_end(lexer);
    }
  }
  return true;
}

// After the terminator word of a here-string: everything up to the line that starts with the
// terminator. The body ends before that line.
static bool scan_here_body(Scanner *scanner, TSLexer *lexer) {
  lexer->result_symbol = HERE_BODY;
  for (;;) {
    // Consume the rest of the line, including the line break.
    while (!lexer->eof(lexer) && lexer->lookahead != '\n') advance(lexer);
    if (lexer->eof(lexer)) {
      lexer->mark_end(lexer);
      return true;
    }
    advance(lexer);
    lexer->mark_end(lexer);
    // Does the next line start with the terminator?
    while (lexer->lookahead == ' ' || lexer->lookahead == '\t') advance(lexer);
    unsigned matched = 0;
    while (matched < scanner->length && lexer->lookahead == (unsigned char)scanner->tag[matched]) {
      advance(lexer);
      matched++;
    }
    if (matched == scanner->length && !is_ident_char(lexer->lookahead)) return true;
  }
}

static bool scan_here_end(Scanner *scanner, TSLexer *lexer) {
  lexer->result_symbol = HERE_END;
  while (lexer->lookahead == ' ' || lexer->lookahead == '\t') skip(lexer);
  for (unsigned i = 0; i < scanner->length; i++) {
    if (lexer->lookahead != (unsigned char)scanner->tag[i]) return false;
    advance(lexer);
  }
  return true;
}


// -- looking ahead ------------------------------------------------------------------------------
//
// jaic decides some things by reading ahead: whether a `(` opens a procedure header or a
// parenthesized expression, whether a `[` opens an array type or an array literal. The scanner
// does the same and answers with a token of no width, so the grammar itself stays unambiguous.

enum Kind { K_EOF, K_IDENT, K_NUMBER, K_STRING, K_DIRECTIVE, K_PUNCT };
enum Punct { P_ARROW = 256, P_FAT_ARROW, P_COLON_EQ, P_COLON_COLON, P_DOT_DOT };

typedef struct {
  int kind;
  int punct;
  char text[40];
} Tok;

#define LOOKAHEAD_TOKENS 4000

static void skip_trivia(TSLexer *lexer) {
  for (;;) {
    while (is_space(lexer->lookahead)) advance(lexer);
    if (lexer->lookahead != '/') return;
    advance(lexer);
    if (lexer->lookahead == '/') {
      while (!lexer->eof(lexer) && lexer->lookahead != '\n') advance(lexer);
    } else if (lexer->lookahead == '*') {
      advance(lexer);
      finish_block_comment(lexer);
    } else {
      // A division sign, not trivia. It is dropped: the groups read ahead do not tell it apart.
      continue;
    }
  }
}

static int read_word(TSLexer *lexer, char *out, int cap) {
  int length = 0;
  while (is_ident_char(lexer->lookahead)) {
    if (length < cap - 1) out[length++] = (char)(lexer->lookahead < 0x80 ? lexer->lookahead : '?');
    advance(lexer);
  }
  out[length] = 0;
  return length;
}

// Skips a here-string after `#string`: its flags, terminator and body.
static void skip_here_string(TSLexer *lexer) {
  char tag[TAG_MAX + 1];
  for (;;) {
    skip_trivia(lexer);
    if (lexer->lookahead != ',') break;
    advance(lexer);
    skip_trivia(lexer);
    if (lexer->lookahead == '\\') {
      advance(lexer);
      if (!lexer->eof(lexer)) advance(lexer);
    } else {
      char flag[8];
      read_word(lexer, flag, sizeof flag);
    }
  }
  int length = read_word(lexer, tag, sizeof tag);
  if (length == 0) return;
  for (;;) {
    while (!lexer->eof(lexer) && lexer->lookahead != '\n') advance(lexer);
    if (lexer->eof(lexer)) return;
    advance(lexer);
    while (lexer->lookahead == ' ' || lexer->lookahead == '\t') advance(lexer);
    int matched = 0;
    while (matched < length && lexer->lookahead == (unsigned char)tag[matched]) {
      advance(lexer);
      matched++;
    }
    if (matched == length && !is_ident_char(lexer->lookahead)) return;
  }
}

static Tok next_token(TSLexer *lexer) {
  Tok tok = {K_EOF, 0, {0}};
  skip_trivia(lexer);
  int32_t c = lexer->lookahead;
  if (lexer->eof(lexer)) return tok;
  if (is_ident_start(c)) {
    tok.kind = K_IDENT;
    read_word(lexer, tok.text, sizeof tok.text);
  } else if (is_digit(c)) {
    tok.kind = K_NUMBER;
    while (is_ident_char(lexer->lookahead)) advance(lexer);
    if (lexer->lookahead == '.') {
      advance(lexer);
      while (is_ident_char(lexer->lookahead)) advance(lexer);
    }
  } else if (c == '"') {
    tok.kind = K_STRING;
    advance(lexer);
    while (!lexer->eof(lexer) && lexer->lookahead != '"') {
      if (lexer->lookahead == '\\') advance(lexer);
      if (!lexer->eof(lexer)) advance(lexer);
    }
    if (!lexer->eof(lexer)) advance(lexer);
  } else if (c == '#') {
    advance(lexer);
    if (is_ident_start(lexer->lookahead)) {
      tok.kind = K_DIRECTIVE;
      read_word(lexer, tok.text, sizeof tok.text);
      if (strcmp(tok.text, "string") == 0) {
        skip_here_string(lexer);
        tok.kind = K_STRING;
      }
    } else {
      tok.kind = K_PUNCT;
      tok.punct = '#';
    }
  } else {
    tok.kind = K_PUNCT;
    advance(lexer);
    int32_t d = lexer->lookahead;
    tok.punct = c;
    if (c == '-' && d == '>') { tok.punct = P_ARROW; advance(lexer); }
    else if (c == '=' && d == '>') { tok.punct = P_FAT_ARROW; advance(lexer); }
    else if (c == ':' && d == '=') { tok.punct = P_COLON_EQ; advance(lexer); }
    else if (c == ':' && d == ':') { tok.punct = P_COLON_COLON; advance(lexer); }
    else if (c == '.' && d == '.') { tok.punct = P_DOT_DOT; advance(lexer); }
  }
  return tok;
}

static bool is_punct(Tok t, int p) { return t.kind == K_PUNCT && t.punct == p; }
static bool is_word(Tok t, const char *w) { return t.kind == K_IDENT && strcmp(t.text, w) == 0; }
static bool is_cast_flag_word(Tok t) {
  return t.kind == K_IDENT && (strcmp(t.text, "no_check") == 0 || strcmp(t.text, "trunc") == 0 ||
                               strcmp(t.text, "truncate") == 0 || strcmp(t.text, "force") == 0);
}
static bool is_cast_word(Tok t) { return is_word(t, "cast") || is_word(t, "xx") || is_cast_flag_word(t); }

// Directives that end a procedure header (jaic's `ProcFlag`s that mark one).
static bool is_header_flag(const char *name) {
  static const char *const flags[] = {
      "c_call", "no_context", "expand", "compiler", "intrinsic", "elsewhere", "foreign", "symmetric",
      "cpp_method", "cpp_return_type_is_non_pod", "runtime_support", "no_debug", "no_abc", "no_aoc",
      "deprecated", "program_export", "modify", "type_info_none", "no_call", "target_features",
  };
  for (unsigned i = 0; i < sizeof flags / sizeof flags[0]; i++)
    if (strcmp(name, flags[i]) == 0) return true;
  return false;
}

typedef struct {
  bool closed;
  bool empty;
  bool top_comma;
  bool params_shape;  // the first tokens read as a parameter: `$T`, `..`, `name:`, `using name`
  bool dot_dot_only;  // `[..]`
  Tok after;
} Group;

// Reads from just after an opening bracket to the matching closing one, and the token after it.
static Group scan_group(TSLexer *lexer) {
  Group group = {false, false, false, false, false, {K_EOF, 0, {0}}};
  int depth = 1;
  Tok first = {K_EOF, 0, {0}}, second = {K_EOF, 0, {0}}, previous = {K_EOF, 0, {0}};
  bool comma_pending = false;
  for (int count = 0; count < LOOKAHEAD_TOKENS; count++) {
    Tok tok = next_token(lexer);
    if (tok.kind == K_EOF) return group;
    if (count == 0) first = tok;
    if (count == 1) second = tok;
    if (comma_pending && !is_cast_flag_word(tok)) group.top_comma = true;
    comma_pending = false;
    if (tok.kind == K_PUNCT) {
      switch (tok.punct) {
        case '(': case '[': case '{': depth++; break;
        case ')': case ']': case '}':
          depth--;
          if (depth == 0) {
            group.closed = true;
            group.empty = count == 0;
            group.dot_dot_only = count == 1 && is_punct(first, P_DOT_DOT);
            if (first.kind == K_PUNCT && (first.punct == '$' || first.punct == P_DOT_DOT)) group.params_shape = true;
            if (first.kind == K_DIRECTIVE && strcmp(first.text, "discard") == 0) group.params_shape = true;
            if (is_word(first, "using") && (second.kind == K_IDENT || is_punct(second, ','))) group.params_shape = true;
            if (first.kind == K_IDENT && !is_word(first, "cast") &&
                (is_punct(second, ':') || is_punct(second, P_COLON_EQ) || is_punct(second, P_COLON_COLON) ||
                 is_punct(second, ',')))
              group.params_shape = true;
            group.after = next_token(lexer);
            return group;
          }
          break;
        case ',':
          if (depth == 1) {
            if (is_cast_word(previous)) comma_pending = true;
            else group.top_comma = true;
          }
          break;
        default: break;
      }
    }
    previous = tok;
  }
  return group;
}

// `$$` is two tokens to `next_token`; a parameter may begin with it.
static bool is_header(const Group *group) {
  if (!group->closed) return false;
  if (is_punct(group->after, P_ARROW) || is_punct(group->after, P_FAT_ARROW)) return true;
  if (group->after.kind == K_DIRECTIVE && is_header_flag(group->after.text)) return true;
  return group->empty || group->params_shape || group->top_comma;
}

// The token after `[...]` starts an element type: a name, a directive, `*`, `[`, `(`, `$` or `..`.
static bool is_array_type(const Group *group) {
  if (!group->closed) return false;
  if (group->dot_dot_only) return true;
  Tok after = group->after;
  switch (after.kind) {
    case K_IDENT: {
      static const char *const NOT_A_TYPE[] = {"then",   "else",   "if",     "for",         "while", "case",
                                               "ifx",    "using",  "return", "defer",       "break", "continue",
                                               "remove", "inline", "no_inline", "push_context"};
      for (size_t i = 0; i < sizeof(NOT_A_TYPE) / sizeof(NOT_A_TYPE[0]); i++) {
        if (strcmp(after.text, NOT_A_TYPE[i]) == 0) return false;
      }
      return true;
    }
    case K_DIRECTIVE: return true;
    case K_PUNCT:
      switch (after.punct) {
        case '*': case '(': case '$': case P_DOT_DOT: return true;
        case '[': return !group->top_comma;
        default: return false;
      }
    default: return false;
  }
}

// A statement ends at a `;`, or without one where the next token starts a new line, closes a
// block, or ends the file. `AUTO_END` is a token of no width. A line that starts with `*`, `+`,
// `-` or `<<` after a statement that ends in `}` begins a new statement rather than continuing
// the expression (`}\n*p = 1;`), so the scanner ends the statement there too.
// Flags that only ever follow a header, so a line that starts with one continues the declaration
// above it. `#foreign`, `#elsewhere`, `#deprecated` and `#program_export` also start a declaration.
static bool continues_header(const char *name) {
  static const char *const flags[] = {"modify", "c_call", "no_context", "expand", "compiler", "intrinsic",
                                      "symmetric", "cpp_method", "runtime_support", "no_debug", "no_call"};
  for (unsigned i = 0; i < sizeof flags / sizeof flags[0]; i++)
    if (strcmp(name, flags[i]) == 0) return true;
  return false;
}

static bool scan_statement_end(TSLexer *lexer, const bool *valid, bool newline, bool *consumed) {
  int32_t c = lexer->lookahead;
  if (valid[AUTO_END]) {
    if (lexer->eof(lexer) || c == '}') {
      lexer->result_symbol = AUTO_END;
      return true;
    }
    if (newline) {
      // `<` continues the expression unless it is the `<<` of a dereference.
      if (c == '<') {
        advance(lexer);
        *consumed = true;
        if (lexer->lookahead == '<') {
          lexer->result_symbol = AUTO_END;
          return true;
        }
        return false;
      }
      // Operators that can only continue an expression, and the `;` itself, do not end it here.
      if (c == '-') {
        advance(lexer);
        *consumed = true;
        if (lexer->lookahead == '>') return false;
        lexer->result_symbol = AUTO_END;
        return true;
      }
      switch (c) {
        case '&': case '|': case '=': case '!': case '>': case '%': case '^': case '.':
        case ',': case ')': case ']': case ':': case '?': case '{': case ';': case '/':
          break;
        case '#': {
          // A flag of a procedure header written on the next line: `-> int\n#modify { ... }`.
          advance(lexer);
          char word[32] = {0};
          int length = 0;
          while (is_ident_char(lexer->lookahead) && length < 31) {
            word[length++] = (char)lexer->lookahead;
            advance(lexer);
          }
          *consumed = true;
          if (continues_header(word)) return false;
          lexer->result_symbol = AUTO_END;
          return true;
        }
        case 'e': case 't': {
          // `else` and `then` continue an `ifx` that was started on an earlier line.
          char word[5] = {0};
          int length = 0;
          while (length < 5 && is_ident_char(lexer->lookahead)) {
            word[length++] = (char)lexer->lookahead;
            advance(lexer);
          }
          *consumed = true;
          if (length < 5 && (strcmp(word, "else") == 0 || strcmp(word, "then") == 0)) return false;
          lexer->result_symbol = AUTO_END;
          return true;
        }
        default:
          lexer->result_symbol = AUTO_END;
          return true;
      }
    }
  }
  return false;
}

// A note runs to the next whitespace, `,`, `;` or unmatched closing bracket. Brackets it opens, and the
// strings inside them, hold whatever they enclose. A `,` or `;` after it is left to the grammar.
static bool scan_note(TSLexer *lexer) {
  advance(lexer);
  if (is_space(lexer->lookahead) || lexer->eof(lexer)) return false;
  int depth = 0;
  while (!lexer->eof(lexer)) {
    int32_t c = lexer->lookahead;
    if (depth == 0 && (is_space(c) || c == ')' || c == ']' || c == '}')) break;
    if (depth == 0 && (c == ',' || c == ';')) {
      // A `,` or `;` that ends the note is left to the grammar; one inside it belongs to it.
      lexer->mark_end(lexer);
      advance(lexer);
      if (lexer->eof(lexer) || is_space(lexer->lookahead) || lexer->lookahead == ')' || lexer->lookahead == ']' ||
          lexer->lookahead == '}') {
        lexer->result_symbol = NOTE;
        return true;
      }
      continue;
    }
    if (c == '(' || c == '[' || c == '{') {
      depth++;
    } else if (c == ')' || c == ']' || c == '}') {
      depth--;
    } else if (c == '"') {
      advance(lexer);
      while (!lexer->eof(lexer) && lexer->lookahead != '"') {
        if (lexer->lookahead == '\\') advance(lexer);
        if (!lexer->eof(lexer)) advance(lexer);
      }
    }
    if (!lexer->eof(lexer)) advance(lexer);
  }
  lexer->mark_end(lexer);
  lexer->result_symbol = NOTE;
  return true;
}

// `inline` and `no_inline` in front of a call or a procedure. Elsewhere they are plain names, such as
// a field called `inline`: a name is followed by `:`, `,`, `;`, `=`, `.`, `)` or the end of the line.
static bool scan_inline_keyword(TSLexer *lexer) {
  char word[10] = {0};
  int length = 0;
  while (is_ident_char(lexer->lookahead) && length < 9) {
    word[length++] = (char)lexer->lookahead;
    advance(lexer);
  }
  if (is_ident_char(lexer->lookahead)) return false;
  if (strcmp(word, "inline") != 0 && strcmp(word, "no_inline") != 0) return false;
  lexer->mark_end(lexer);
  while (lexer->lookahead == ' ' || lexer->lookahead == '\t') advance(lexer);
  switch (lexer->lookahead) {
    case ':': case ',': case ';': case '=': case '.': case ')': case ']': case '}': case '\n': case '\r': case 0:
      return false;
    default:
      lexer->result_symbol = INLINE_KEYWORD;
      return true;
  }
}

// The text of a quoted string, up to the closing quote or an escape.
static bool scan_string_content(TSLexer *lexer) {
  bool any = false;
  while (!lexer->eof(lexer) && lexer->lookahead != '"' && lexer->lookahead != '\\') {
    advance(lexer);
    any = true;
  }
  if (!any) return false;
  lexer->mark_end(lexer);
  lexer->result_symbol = STRING_CONTENT;
  return true;
}

bool tree_sitter_jai_external_scanner_scan(void *payload, TSLexer *lexer, const bool *valid) {
  Scanner *scanner = (Scanner *)payload;
  if (valid[ERROR_SENTINEL]) return false;

  if (valid[STRING_CONTENT]) return scan_string_content(lexer);
  if (valid[HERE_BODY]) return scan_here_body(scanner, lexer);
  if (valid[HERE_END]) return scan_here_end(scanner, lexer);

  // Tokens of no width end where the scan started.
  lexer->mark_end(lexer);
  bool newline = false;
  bool skipped = false;
  while (is_space(lexer->lookahead)) {
    if (lexer->lookahead == '\n') newline = true;
    skipped = true;
    skip(lexer);
  }

  if (valid[NOTE] && lexer->lookahead == '@') return scan_note(lexer);

  // The `(` of `using,only(a)`, `#run,stallable(x)` or `return,invoker(x)` touches the name before it.
  if (valid[ADJACENT_PAREN] && !skipped && lexer->lookahead == '(') {
    lexer->result_symbol = ADJACENT_PAREN;
    return true;
  }

  if (lexer->lookahead == '/') {
    advance(lexer);
    if (lexer->lookahead != '*') return false;
    advance(lexer);
    finish_block_comment(lexer);
    lexer->mark_end(lexer);
    lexer->result_symbol = BLOCK_COMMENT;
    return true;
  }

  if (valid[AUTO_END]) {
    bool consumed = false;
    if (scan_statement_end(lexer, valid, newline, &consumed)) return true;
    if (consumed) return false;
  }

  if (lexer->lookahead == '(') {
    if (valid[CALL_OPEN]) {
      lexer->result_symbol = CALL_OPEN;
      return true;
    }
    if (valid[HEADER_PAREN] || valid[RETURN_PAREN]) {
      advance(lexer);
      Group group = scan_group(lexer);
      if (valid[RETURN_PAREN] && group.closed && !is_punct(group.after, P_ARROW)) {
        lexer->result_symbol = RETURN_PAREN;
        return true;
      }
      if (valid[HEADER_PAREN] && is_header(&group)) {
        lexer->result_symbol = HEADER_PAREN;
        return true;
      }
    }
    return false;
  }

  // `x[i]`: a bracket that touches the value before it is an index, not an array type.
  if (lexer->lookahead == '[' && valid[INDEX_OPEN] && !skipped) {
    lexer->result_symbol = INDEX_OPEN;
    return true;
  }

  if (lexer->lookahead == '[' && valid[ARRAY_TYPE_OPEN]) {
    advance(lexer);
    Group group = scan_group(lexer);
    if (is_array_type(&group)) {
      lexer->result_symbol = ARRAY_TYPE_OPEN;
      return true;
    }
    return false;
  }

  if (valid[HERE_TAG] && is_ident_start(lexer->lookahead)) {
    scanner->length = 0;
    while (is_ident_char(lexer->lookahead) && scanner->length < TAG_MAX) {
      scanner->tag[scanner->length++] = (char)lexer->lookahead;
      advance(lexer);
    }
    lexer->mark_end(lexer);
    lexer->result_symbol = HERE_TAG;
    return true;
  }

  if (valid[NUMBER] && (is_digit(lexer->lookahead) || lexer->lookahead == '.')) return scan_number(lexer);
  if (valid[INLINE_KEYWORD] && is_ident_start(lexer->lookahead)) return scan_inline_keyword(lexer);
  return false;
}
