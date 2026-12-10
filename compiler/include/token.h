/*
 * token.h — Lexical token kinds and the Token record produced by the lexer.
 */
#ifndef CMINOR_TOKEN_H
#define CMINOR_TOKEN_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum TokenKind {
  /* Keywords */
  TOK_INT = 0,
  TOK_VOID,
  TOK_IF,
  TOK_ELSE,
  TOK_WHILE,
  TOK_FOR,
  TOK_BREAK,
  TOK_CONTINUE,
  TOK_RETURN,

  /* Literals and names */
  TOK_INT_LIT,
  TOK_IDENT,

  /* Punctuation */
  TOK_LPAREN,
  TOK_RPAREN,
  TOK_LBRACE,
  TOK_RBRACE,
  TOK_SEMI,
  TOK_COMMA,

  /* Operators (also covers assignment and logical ops) */
  TOK_PLUS,
  TOK_MINUS,
  TOK_STAR,
  TOK_SLASH,
  TOK_PERCENT,
  TOK_LT,
  TOK_LE,
  TOK_GT,
  TOK_GE,
  TOK_EQ,
  TOK_NE,
  TOK_NOT,
  TOK_AND,
  TOK_OR,
  TOK_ASSIGN,

  TOK_EOF,
  TOK_KIND_COUNT
} TokenKind;

/*
 * lexeme points into the SourceFile buffer or a lexer string pool; not owned by
 * the consumer.  int_value is valid only when kind == TOK_INT_LIT.
 */
typedef struct Token {
  TokenKind kind;
  const char *lexeme;
  int line;
  int col;
  int end_col; /* exclusive column after the token lexeme */
  const char *path; /* source path for dumps; not owned */
  int int_value;
} Token;

const char *token_kind_name(TokenKind kind);

#ifdef __cplusplus
}
#endif

#endif /* CMINOR_TOKEN_H */