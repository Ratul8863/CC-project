/* Bundle types for Bison YYSTYPE — shared by parser.y prologue and %code requires. */
#ifndef CMINOR_PARSER_BUNDLES_H
#define CMINOR_PARSER_BUNDLES_H

#include <stdbool.h>
#include <stddef.h>

#include "ast.h"

typedef struct CmParamBundle {
  Param *items;
  size_t count;
  size_t capacity;
  bool is_void_params;
} ParamBundle;

typedef struct CmBlockBundle {
  BlockItem *items;
  size_t count;
  size_t capacity;
} BlockBundle;

typedef struct CmExternalBundle {
  External *items;
  size_t count;
  size_t capacity;
} ExternalBundle;

typedef struct CmExprBundle {
  Expr **items;
  size_t count;
  size_t capacity;
} ExprBundle;

typedef struct CmForInitVal {
  LocalDecl *local;
  Expr *expr;
} ForInitVal;

#endif /* CMINOR_PARSER_BUNDLES_H */
