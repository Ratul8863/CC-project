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
      "nullptr", NULL};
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
  cm_tok_line = yylineno;
  cm_tok_col = cm_col;
  cm_was_line_start = cm_at_line_start;
  for (int i = 0; i < yyleng; i++) {
    if (yytext[i] == '\n') {
      cm_at_line_start = 1;
      cm_col = 1;
      /* yylineno is maintained by Flex %option yylineno */
    } else {
      cm_at_line_start = 0;
      cm_col++;
    }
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
                   yylineno, cm_col);                                                          \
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

{WS}                    { /* skipped */ }
{LINE_COMMENT}          { /* skipped */ }
{BLOCK_COMMENT}         { /* skipped */ }
"/"\*([^*]|\*+[^*/])*\*? {
                          /* Unterminated block comment (greedy fallback). */
                          diag_error(cm_lex_bag, DIAG_LEXICAL_ERROR, "unterminated block comment",
                                     cm_lex_path, yylineno, cm_col);
                        }

"\\"[\r]?\n             {
                          diag_error(cm_lex_bag, DIAG_UNSUPPORTED_LINE_SPLICING,
                                       "backslash line-splicing is not supported", cm_lex_path,
                                       yylineno, cm_col);
                        }

"#"                     {
                          if (cm_was_line_start) {
                            diag_error(cm_lex_bag, DIAG_UNSUPPORTED_PREPROCESSING_DIRECTIVE,
                                         "preprocessing directives are not supported", cm_lex_path,
                                         yylineno, cm_col);
                            int c;
                            while ((c = input()) && c != '\n' && c != EOF) {
                            }
                            if (c == '\n') {
                              unput(c);
                            }
                          } else {
                            diag_error(cm_lex_bag, DIAG_LEXICAL_ERROR, "unexpected '#'", cm_lex_path,
                                       yylineno, cm_col);
                          }
                        }

"%:"                    {
                          if (cm_was_line_start) {
                            diag_error(cm_lex_bag, DIAG_UNSUPPORTED_PREPROCESSING_DIRECTIVE,
                                         "preprocessing directives are not supported", cm_lex_path,
                                         yylineno, cm_col);
                            int c;
                            while ((c = input()) && c != '\n' && c != EOF) {
                            }
                            if (c == '\n') {
                              unput(c);
                            }
                          } else {
                            diag_error(cm_lex_bag, DIAG_LEXICAL_ERROR, "unexpected digraph '%:'",
                                       cm_lex_path, yylineno, cm_col);
                          }
                        }

{UNSUPPORTED3}          {
                          diag_error(cm_lex_bag, DIAG_UNSUPPORTED_FEATURE, "operator is not supported",
                                     cm_lex_path, yylineno, cm_col);
                        }
{UNSUPPORTED2}          {
                          diag_error(cm_lex_bag, DIAG_UNSUPPORTED_FEATURE, "operator is not supported",
                                     cm_lex_path, yylineno, cm_col);
                        }
"?"                     {
                          diag_error(cm_lex_bag, DIAG_UNSUPPORTED_FEATURE, "operator '?' is not supported",
                                     cm_lex_path, yylineno, cm_col);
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
                                       cm_lex_path, yylineno, cm_col);
                        }
0[bB][01]*              {
                          diag_error(cm_lex_bag, DIAG_UNSUPPORTED_FEATURE,
                                       "non-decimal integer literal is not supported",
                                       cm_lex_path, yylineno, cm_col);
                        }
0{DIGIT}+               {
                          diag_error(cm_lex_bag, DIAG_UNSUPPORTED_FEATURE,
                                       "leading-zero integer literal is not supported",
                                       cm_lex_path, yylineno, cm_col);
                        }
{DIGIT}+                {
                          char *end = NULL;
                          unsigned long long v = strtoull(yytext, &end, 10);
                          if (end == yytext || *end != '\0' || v > 2147483647ULL) {
                            diag_error(cm_lex_bag, DIAG_UNSUPPORTED_FEATURE,
                                         "integer literal exceeds 2147483647", cm_lex_path,
                                         yylineno, cm_col);
                          } else {
                            yylval.ival = (int)v;
                            RETURN_AT_LINE_START(TOK_INT_LIT);
                          }
                        }

{IDENT}                 {
                          if (cm_is_reserved_c23(yytext)) {
                            diag_error(cm_lex_bag, DIAG_UNSUPPORTED_FEATURE,
                                         "reserved word is not a C Minor identifier", cm_lex_path,
                                         yylineno, cm_col);
                          } else {
                            yylval.sval = cm_strdup(yytext);
                            RETURN_AT_LINE_START(TOK_IDENT);
                          }
                        }

'([^\\'\n]|\\.)*'       {
                          diag_error(cm_lex_bag, DIAG_UNSUPPORTED_FEATURE,
                                       "string/character literals are not supported", cm_lex_path,
                                       yylineno, cm_col);
                        }
\"([^\\\"\n]|\\.)*\"    {
                          diag_error(cm_lex_bag, DIAG_UNSUPPORTED_FEATURE,
                                       "string/character literals are not supported", cm_lex_path,
                                       yylineno, cm_col);
                        }

.                       {
                          if ((unsigned char)yytext[0] > 127) {
                            diag_error(cm_lex_bag, DIAG_LEXICAL_ERROR,
                                         "unsupported non-ASCII character", cm_lex_path, yylineno,
                                         cm_col);
                          } else {
                            diag_error(cm_lex_bag, DIAG_LEXICAL_ERROR, "unknown character",
                                       cm_lex_path, yylineno, cm_col);
                          }
                        }

%%
