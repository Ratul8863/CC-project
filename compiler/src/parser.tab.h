/* Abridged Bison token definitions for C Minor (regenerate with: bison -d parser.y). */
#ifndef YY_PARSER_TAB_H_INCLUDED
#define YY_PARSER_TAB_H_INCLUDED

#include <stddef.h>

enum yytokentype {
  TOK_YYEMPTY = -2,
  TOK_YYEOF = 0,
  TOK_YYerror = 256,
  TOK_YYUNDEF = 257,
  TOK_INT = 258,
  TOK_VOID = 259,
  TOK_IF = 260,
  TOK_ELSE = 261,
  TOK_WHILE = 262,
  TOK_FOR = 263,
  TOK_BREAK = 264,
  TOK_CONTINUE = 265,
  TOK_RETURN = 266,
  TOK_INT_LIT = 267,
  TOK_IDENT = 268,
  TOK_LPAREN = 269,
  TOK_RPAREN = 270,
  TOK_LBRACE = 271,
  TOK_RBRACE = 272,
  TOK_SEMI = 273,
  TOK_COMMA = 274,
  TOK_PLUS = 275,
  TOK_MINUS = 276,
  TOK_STAR = 277,
  TOK_SLASH = 278,
  TOK_PERCENT = 279,
  TOK_LT = 280,
  TOK_LE = 281,
  TOK_GT = 282,
  TOK_GE = 283,
  TOK_EQ = 284,
  TOK_NE = 285,
  TOK_NOT = 286,
  TOK_AND = 287,
  TOK_OR = 288,
  TOK_ASSIGN = 289
};
#define YYTOKENTYPE enum yytokentype

typedef union YYSTYPE {
  int ival;
  char *sval;
  struct Expr *expr;
  struct Stmt *stmt;
  struct Block *block;
  struct LocalDecl *local;
  struct Param *param;
  struct FuncDecl *func_decl;
  struct FuncDef *func_def;
  struct External *external;
  struct Program *program;
  struct Param *param_list;
} YYSTYPE;

extern YYSTYPE yylval;

int yyparse(void);

#endif /* YY_PARSER_TAB_H_INCLUDED */