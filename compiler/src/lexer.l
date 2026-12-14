%{
/*
 * lexer.l — Flex scanner for C Minor (GNU Flex).
 * Do not include token.h here — Bison's TOK_* live in parser.tab.h.
 */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "diagnostics.h"
#include "compiler.h"
#include "parser.tab.h"

static DiagnosticBag *cm_lex_bag = NULL;
static const char *cm_lex_path = "";
static int cm_line = 1; /* own counter: yylineno advances before YY_USER_ACTION runs */
static int cm_col = 1;
static int cm_tok_col = 1;
static int cm_tok_line = 1;
static int cm_at_line_start = 1;
static int cm_was_line_start = 1;
static int cm_token_count = 0;
static int cm_token_limit_hit = 0;

static char *cm_strdup(const char *s) {
  if (!s) {
    return NULL;
  }
  size_t n = strlen(s) + 1;
  char *p = malloc(n);
  if (!p) {
    abort();
  }
  memcpy(p, s, n);
  return p;
}

static int cm_is_reserved_c23(const char *id) {
  static const char *R[] = {
      "auto", "bool", "char", "const", "default", "do", "double", "enum", "extern", "float",
      "goto", "inline", "long", "register", "restrict", "short", "signed", "sizeof", "static",
      "struct", "switch", "typedef", "union", "unsigned", "volatile", "case", "true", "false",
      "nullptr", "alignas", "alignof", "constexpr", "static_assert", "thread_local", "typeof",
      "typeof_unqual", "_Alignas", "_Alignof", "_Atomic", "_BitInt", "_Bool", "_Complex",
      "_Decimal128", "_Decimal32", "_Decimal64", "_Generic", "_Imaginary", "_Noreturn",
      "_Static_assert", "_Thread_local", NULL};
  for (int i = 0; R[i]; i++) {
    if (strcmp(id, R[i]) == 0) {
      return 1;
    }
  }
  return 0;
}

void cm_lexer_bind(DiagnosticBag *bag, const char *path) {
  cm_lex_bag = bag;
  cm_lex_path = path ? path : "";
  cm_line = 1;
  cm_col = 1;
  cm_tok_col = 1;
  cm_tok_line = 1;
  cm_at_line_start = 1;
  cm_token_count = 0;
  cm_token_limit_hit = 0;
  yylineno = 1;
}

int cm_lexer_tok_line(void) { return cm_tok_line; }
int cm_lexer_tok_col(void) { return cm_tok_col; }
int cm_lexer_token_count(void) { return cm_token_count; }

static void cm_user_action(void) {
  /* Capture start location before advancing past this match. */
  cm_tok_line = cm_line;
  cm_tok_col = cm_col;
  cm_was_line_start = cm_at_line_start;
  for (int i = 0; i < yyleng; i++) {
    if (yytext[i] == '\n') {
      cm_at_line_start = 1;
      cm_line++;
      cm_col = 1;
    } else {
      cm_at_line_start = 0;
      cm_col++;
    }
  }
  /* Bison %locations: 1-based start, inclusive end column. */
  yylloc.first_line = cm_tok_line;
  yylloc.first_column = cm_tok_col;
  yylloc.last_line = cm_line;
  yylloc.last_column = cm_col > 1 ? cm_col - 1 : 1;
}

/*
 * Whitespace and comments are not "items" for directive detection (CM-LEX-005):
 * a # after leading blanks or a comment on the same line is still a directive.
 */
static void cm_keep_line_start(void) {
  if (cm_was_line_start) {
    cm_at_line_start = 1;
  }
}
#define YY_USER_ACTION cm_user_action();
#define RETURN_AT_LINE_START(tok)                                                              \
  do {                                                                                         \
    cm_at_line_start = 0;                                                                      \
    if (!cm_token_limit_hit) {                                                                 \
      cm_token_count++;                                                                        \
      if (cm_token_count > CMINOR_MAX_TOKENS) {                                                \
        cm_token_limit_hit = 1;                                                                \
        diag_error(cm_lex_bag, DIAG_LIMIT_ERROR, "token count exceeds 4000", cm_lex_path,       \
                   cm_tok_line, cm_tok_col);                                                          \
      }                                                                                        \
    }                                                                                          \
    return (tok);                                                                              \
  } while (0)

%}

%option noyywrap yylineno

DIGIT       [0-9]
IDENT       [_a-zA-Z][_a-zA-Z0-9]*
WS          [ \t\v\f\r]+
LINE_COMMENT \/\/[^\n\r]*
BLOCK_COMMENT "/"\*([^*]|\*+[^*/])*\*+"/"

UNSUPPORTED2 "<<"|">>"|"->"|"++"|"--"
UNSUPPORTED3 "<<="|">>="|"+="|"-="|"*="|"/="|"%="|"&="|"|="|"^="

%%

\n                      { /* line advance tracked in cm_user_action */ }
{WS}                    { cm_keep_line_start(); }
{LINE_COMMENT}          { cm_keep_line_start(); }
{BLOCK_COMMENT}         { cm_keep_line_start(); }
"/"\*([^*]|\*+[^*/])*\*? {
                          /* Unterminated block comment (greedy fallback). */
                          diag_error(cm_lex_bag, DIAG_LEXICAL_ERROR, "unterminated block comment",
                                     cm_lex_path, cm_tok_line, cm_tok_col);
                        }

"\\"[\r]?\n             {
                          diag_error(cm_lex_bag, DIAG_UNSUPPORTED_LINE_SPLICING,
                                       "backslash line-splicing is not supported", cm_lex_path,
                                       cm_tok_line, cm_tok_col);
                        }

"#"                     {
                          if (cm_was_line_start) {
                            diag_error(cm_lex_bag, DIAG_UNSUPPORTED_PREPROCESSING_DIRECTIVE,
                                         "preprocessing directives are not supported", cm_lex_path,
                                         cm_tok_line, cm_tok_col);
                            int c;
                            while ((c = input()) && c != '\n' && c != EOF) {
                            }
                            if (c == '\n') {
                              unput(c);
                            }
                          } else {
                            diag_error(cm_lex_bag, DIAG_LEXICAL_ERROR, "unexpected '#'", cm_lex_path,
                                       cm_tok_line, cm_tok_col);
                          }
                        }

"%:"                    {
                          if (cm_was_line_start) {
                            diag_error(cm_lex_bag, DIAG_UNSUPPORTED_PREPROCESSING_DIRECTIVE,
                                         "preprocessing directives are not supported", cm_lex_path,
                                         cm_tok_line, cm_tok_col);
                            int c;
                            while ((c = input()) && c != '\n' && c != EOF) {
                            }
                            if (c == '\n') {
                              unput(c);
                            }
                          } else {
                            diag_error(cm_lex_bag, DIAG_LEXICAL_ERROR, "unexpected digraph '%:'",
                                       cm_lex_path, cm_tok_line, cm_tok_col);
                          }
                        }

{UNSUPPORTED3}          {
                          diag_error(cm_lex_bag, DIAG_UNSUPPORTED_FEATURE, "operator is not supported",
                                     cm_lex_path, cm_tok_line, cm_tok_col);
                        }
{UNSUPPORTED2}          {
                          diag_error(cm_lex_bag, DIAG_UNSUPPORTED_FEATURE, "operator is not supported",
                                     cm_lex_path, cm_tok_line, cm_tok_col);
                        }
"?"                     {
                          diag_error(cm_lex_bag, DIAG_UNSUPPORTED_FEATURE, "operator '?' is not supported",
                                     cm_lex_path, cm_tok_line, cm_tok_col);
                        }

"int"                   { RETURN_AT_LINE_START(TOK_INT); }
"void"                  { RETURN_AT_LINE_START(TOK_VOID); }
"if"                    { RETURN_AT_LINE_START(TOK_IF); }
"else"                  { RETURN_AT_LINE_START(TOK_ELSE); }
"while"                 { RETURN_AT_LINE_START(TOK_WHILE); }
"for"                   { RETURN_AT_LINE_START(TOK_FOR); }
"break"                 { RETURN_AT_LINE_START(TOK_BREAK); }
"continue"              { RETURN_AT_LINE_START(TOK_CONTINUE); }
"return"                { RETURN_AT_LINE_START(TOK_RETURN); }

"<="                    { RETURN_AT_LINE_START(TOK_LE); }
">="                    { RETURN_AT_LINE_START(TOK_GE); }
"=="                    { RETURN_AT_LINE_START(TOK_EQ); }
"!="                    { RETURN_AT_LINE_START(TOK_NE); }
"&&"                    { RETURN_AT_LINE_START(TOK_AND); }
"||"                    { RETURN_AT_LINE_START(TOK_OR); }

"+"                     { RETURN_AT_LINE_START(TOK_PLUS); }
"-"                     { RETURN_AT_LINE_START(TOK_MINUS); }
"*"                     { RETURN_AT_LINE_START(TOK_STAR); }
"/"                     { RETURN_AT_LINE_START(TOK_SLASH); }
"%"                     { RETURN_AT_LINE_START(TOK_PERCENT); }
"<"                     { RETURN_AT_LINE_START(TOK_LT); }
">"                     { RETURN_AT_LINE_START(TOK_GT); }
"!"                     { RETURN_AT_LINE_START(TOK_NOT); }
"="                     { RETURN_AT_LINE_START(TOK_ASSIGN); }
"("                     { RETURN_AT_LINE_START(TOK_LPAREN); }
")"                     { RETURN_AT_LINE_START(TOK_RPAREN); }
"{"                     { RETURN_AT_LINE_START(TOK_LBRACE); }
"}"                     { RETURN_AT_LINE_START(TOK_RBRACE); }
";"                     { RETURN_AT_LINE_START(TOK_SEMI); }
","                     { RETURN_AT_LINE_START(TOK_COMMA); }

0[xX][0-9A-Fa-f]*       {
                          diag_error(cm_lex_bag, DIAG_UNSUPPORTED_FEATURE,
                                       "non-decimal integer literal is not supported",
                                       cm_lex_path, cm_tok_line, cm_tok_col);
                        }
0[bB][01]*              {
                          diag_error(cm_lex_bag, DIAG_UNSUPPORTED_FEATURE,
                                       "non-decimal integer literal is not supported",
                                       cm_lex_path, cm_tok_line, cm_tok_col);
                        }
0{DIGIT}+               {
                          diag_error(cm_lex_bag, DIAG_UNSUPPORTED_FEATURE,
                                       "leading-zero integer literal is not supported",
                                       cm_lex_path, cm_tok_line, cm_tok_col);
                        }
{DIGIT}+                {
                          char *end = NULL;
                          unsigned long long v = strtoull(yytext, &end, 10);
                          if (end == yytext || *end != '\0' || v > 2147483647ULL) {
                            diag_error(cm_lex_bag, DIAG_UNSUPPORTED_FEATURE,
                                         "integer literal exceeds 2147483647", cm_lex_path,
                                         cm_tok_line, cm_tok_col);
                          } else {
                            yylval.ival = (int)v;
                            RETURN_AT_LINE_START(TOK_INT_LIT);
                          }
                        }

{DIGIT}({DIGIT}|[A-Za-z_.])*  {
                          diag_error(cm_lex_bag, DIAG_UNSUPPORTED_FEATURE,
                                       "unsupported or malformed numeric literal (only decimal int literals are allowed)",
                                       cm_lex_path, cm_tok_line, cm_tok_col);
                          /* Keep parsing as if a literal were here: the error above already fails
                           * the compile; this avoids a cascading "unexpected ;" syntax error. */
                          yylval.ival = 0;
                          RETURN_AT_LINE_START(TOK_INT_LIT);
                        }

"["|"]"                 {
                          diag_error(cm_lex_bag, DIAG_UNSUPPORTED_FEATURE,
                                       "arrays are not supported in C Minor", cm_lex_path,
                                       cm_tok_line, cm_tok_col);
                        }
"&"|"|"|"^"|"~"         {
                          diag_error(cm_lex_bag, DIAG_UNSUPPORTED_FEATURE,
                                       "bitwise operators are not supported in C Minor", cm_lex_path,
                                       cm_tok_line, cm_tok_col);
                        }
"."|":"                 {
                          diag_error(cm_lex_bag, DIAG_UNSUPPORTED_FEATURE,
                                       "operator is not supported in C Minor", cm_lex_path,
                                       cm_tok_line, cm_tok_col);
                        }

{IDENT}                 {
                          if (cm_is_reserved_c23(yytext)) {
                            diag_error(cm_lex_bag, DIAG_UNSUPPORTED_FEATURE,
                                         "reserved word is not a C Minor identifier", cm_lex_path,
                                         cm_tok_line, cm_tok_col);
                          } else {
                            yylval.sval = cm_strdup(yytext);
                            RETURN_AT_LINE_START(TOK_IDENT);
                          }
                        }

'([^\\'\n]|\\.)*'       {
                          diag_error(cm_lex_bag, DIAG_UNSUPPORTED_FEATURE,
                                       "string/character literals are not supported", cm_lex_path,
                                       cm_tok_line, cm_tok_col);
                        }
\"([^\\\"\n]|\\.)*\"    {
                          diag_error(cm_lex_bag, DIAG_UNSUPPORTED_FEATURE,
                                       "string/character literals are not supported", cm_lex_path,
                                       cm_tok_line, cm_tok_col);
                        }

.                       {
                          if ((unsigned char)yytext[0] > 127) {
                            diag_error(cm_lex_bag, DIAG_LEXICAL_ERROR,
                                         "unsupported non-ASCII character", cm_lex_path, cm_tok_line,
                                         cm_tok_col);
                          } else {
                            diag_error(cm_lex_bag, DIAG_LEXICAL_ERROR, "unknown character",
                                       cm_lex_path, cm_tok_line, cm_tok_col);
                          }
                        }

%%
