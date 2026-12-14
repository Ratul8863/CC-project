/*
 * c17.h — Extended C mode (--lang=c17): internal interfaces.
 *
 * Extended C mode is a separate front end that shares the driver, diagnostics,
 * source loading and the llc backend with the C Minor baseline. The C Minor
 * lexer/parser/semantic/IR modules are not used or changed by this mode, so the
 * SRS baseline behaviour stays byte-identical.
 *
 * Phases (each has a dump): preprocessing+lexing (--dump-tokens), parsing
 * (--dump-ast), semantic analysis (--dump-symbols), student IR (--dump-ir),
 * LLVM lowering (--emit-backend-ir), llc (.s).
 */
#ifndef C17_H
#define C17_H

#include "diagnostics.h"
#include "source.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

/* ---------- memory: everything lives until c17_free_all() ---------- */
void *c17_alloc(size_t n);
char *c17_strdup(const char *s);
char *c17_strndup(const char *s, size_t n);
char *c17_fmt(const char *fmt, ...);
void c17_free_all(void);

/* ---------- growable string ---------- */
typedef struct C17Buf {
  char *data;
  size_t len, cap;
} C17Buf;
void c17_buf_puts(C17Buf *b, const char *s);
void c17_buf_putn(C17Buf *b, const char *s, size_t n);
void c17_buf_printf(C17Buf *b, const char *fmt, ...);

/* ---------- diagnostics context ---------- */
typedef struct C17Ctx {
  DiagnosticBag *bag;
  const char *main_path;
  int error_count;
} C17Ctx;
extern C17Ctx *c17_ctx;

/* ---------- tokens ---------- */
typedef enum CTokKind {
  CT_IDENT,
  CT_KEYWORD,
  CT_PUNCT,
  CT_STR,
  CT_NUM,   /* converted pp-number */
  CT_PPNUM, /* raw preprocessing number */
  CT_EOF
} CTokKind;

struct CType;
struct CHideset;

typedef struct CTok {
  CTokKind kind;
  struct CTok *next;
  char *text; /* exact spelling */
  int len;
  /* numeric literal value */
  int64_t ival;
  double fval;
  struct CType *ty; /* type of number / string literal */
  /* string literal: decoded bytes (str_len includes the terminating NUL) */
  char *str;
  int str_len;
  /* char literal flag (CT_NUM produced from 'x') */
  bool is_char;
  /* location */
  const char *file;
  int line, col;
  bool from_main; /* token originates in the user's file (directly or via a macro use there) */
  bool at_bol;    /* first token on its line */
  bool has_space; /* preceded by whitespace */
  struct CHideset *hideset;
  struct CTok *origin; /* macro-expanded token: the macro use it came from */
} CTok;

CTok *c17_tokenize(const char *file, const char *text, bool is_main);
CTok *c17_preprocess(CTok *tok);
void c17_convert_tokens(CTok *tok);
bool c17_equal(const CTok *tok, const char *s);
void c17_error_tok(const CTok *tok, DiagnosticCategory cat, const char *fmt, ...);
void c17_note_tok(const CTok *tok, const char *fmt, ...);
const char *c17_builtin_header(const char *name);

/* ---------- types ---------- */
typedef enum CTypeKind {
  TY_VOID,
  TY_BOOL,
  TY_CHAR,
  TY_SHORT,
  TY_INT,
  TY_LONG,
  TY_LLONG,
  TY_FLOAT,
  TY_DOUBLE,
  TY_ENUM,
  TY_PTR,
  TY_ARRAY,
  TY_FUNC,
  TY_STRUCT,
  TY_UNION
} CTypeKind;

typedef struct CMember {
  struct CMember *next;
  struct CType *ty;
  CTok *name;
  int offset;
  int idx;
} CMember;

typedef struct CType {
  CTypeKind kind;
  int size;
  int align;
  bool is_unsigned;
  bool is_const;
  struct CType *origin; /* unqualified original for qualified copies */
  struct CType *base;   /* pointee / element */
  int array_len;        /* -1: incomplete */
  /* function */
  struct CType *ret;
  struct CType *params; /* linked via next */
  bool is_variadic;
  bool has_proto;
  struct CType *next;
  /* struct/union */
  CMember *members;
  bool is_complete;
  char *tag;
  /* declarator info */
  CTok *name;
  CTok *name_pos;
} CType;

extern CType *ty_void, *ty_bool, *ty_char, *ty_schar, *ty_uchar, *ty_short, *ty_ushort, *ty_int,
    *ty_uint, *ty_long, *ty_ulong, *ty_llong, *ty_ullong, *ty_float, *ty_double;

void c17_types_init(void);
bool ty_is_integer(const CType *t);
bool ty_is_flonum(const CType *t);
bool ty_is_arith(const CType *t);
bool ty_is_scalar(const CType *t);
bool ty_is_ptrlike(const CType *t); /* pointer or array */
CType *ty_copy(const CType *t);
CType *ty_pointer_to(CType *base);
CType *ty_array_of(CType *base, int len);
CType *ty_func(CType *ret);
CType *ty_enum(void);
CType *ty_struct(void);
bool ty_compatible(const CType *a, const CType *b);
char *ty_str(const CType *t);        /* C spelling, e.g. "const char *" */
char *ty_str_compact(const CType *t); /* no spaces, for dumps */
const char *ty_ir(const CType *t);    /* IR/LLVM scalar type: i8 i16 i32 i64 float double ptr void */
CType *ty_unqual(CType *t);

/* ---------- AST ---------- */
typedef enum CNodeKind {
  /* expressions */
  ND_NUM,
  ND_STR,
  ND_VAR,
  ND_ADD,
  ND_SUB,
  ND_MUL,
  ND_DIV,
  ND_MOD,
  ND_SHL,
  ND_SHR,
  ND_BITAND,
  ND_BITOR,
  ND_BITXOR,
  ND_EQ,
  ND_NE,
  ND_LT,
  ND_LE,
  ND_LOGAND,
  ND_LOGOR,
  ND_NEG,
  ND_NOT,
  ND_BITNOT,
  ND_ADDR,
  ND_DEREF,
  ND_MEMBER,
  ND_ASSIGN, /* op: 0 for '=', else binary kind for compound assignment */
  ND_COND,
  ND_COMMA,
  ND_CALL,
  ND_CAST,
  ND_PREINC,
  ND_PREDEC,
  ND_POSTINC,
  ND_POSTDEC,
  ND_SIZEOF_EXPR, /* folded by sema */
  ND_SIZEOF_TYPE,
  ND_INDEX,
  ND_INIT_LIST, /* compound initializer (only inside declarations) */
  /* statements */
  ND_BLOCK,
  ND_IF,
  ND_WHILE,
  ND_DO,
  ND_FOR,
  ND_SWITCH,
  ND_CASE,
  ND_DEFAULT,
  ND_BREAK,
  ND_CONTINUE,
  ND_RETURN,
  ND_GOTO,
  ND_LABEL,
  ND_EXPR_STMT,
  ND_DECL,
  ND_NULL
} CNodeKind;

struct CObj;

typedef struct CNode {
  CNodeKind kind;
  struct CNode *next;
  CTok *tok;
  CType *ty;
  struct CNode *lhs, *rhs;
  /* if/loops */
  struct CNode *cond, *then, *els, *init, *inc;
  struct CNode *body; /* block / function body: linked list */
  /* call */
  struct CNode *args;
  CType *func_ty;
  char *func_name; /* direct call */
  /* var / decl */
  struct CObj *var;
  char *name; /* unresolved identifier */
  /* member */
  CMember *member;
  /* numbers */
  int64_t ival;
  double fval;
  /* string literal */
  char *str;
  int str_len;
  /* compound assignment operator kind */
  CNodeKind op;
  /* switch */
  struct CNode *cases;
  struct CNode *default_case;
  struct CNode *case_next;
  int64_t case_val;
  char *label_id; /* IR label for case/labels */
  /* goto / label */
  char *label;
  /* designator for init list items: index (-1 none) */
  int init_index;
  CMember *init_member;
  bool is_implicit; /* compiler-inserted cast */
  bool is_lvalue;
} CNode;

/* ---------- symbols ---------- */
typedef enum CObjKind { OBJ_VAR, OBJ_FUNC, OBJ_TYPEDEF, OBJ_ENUMCONST } CObjKind;

typedef struct CObj {
  struct CObj *next;
  CObjKind kind;
  char *name;
  CType *ty;
  CTok *tok;
  bool is_local;
  bool is_param;
  bool is_static;
  bool is_extern;
  bool is_definition;
  bool is_inline;
  bool is_used;
  bool from_main;
  int scope_depth;
  int scope_id;
  int64_t enum_val;
  char *ir_name; /* unique IR/LLVM name */
  /* globals */
  CNode *init; /* initializer expression / list (globals and locals) */
  /* functions */
  struct CObj *params;    /* ordered, chained by param_next */
  struct CObj *param_next;
  struct CObj *locals; /* all locals incl. params */
  CNode *body;
  int stack_id;
} CObj;

typedef struct CProgram {
  CObj *globals;   /* functions and global variables, in order */
  CObj *symbols;   /* every declared symbol (for --dump-symbols), in order */
  CNode *ast_top;  /* top-level declarations as ND_DECL / function nodes for AST dump */
  int string_count;
} CProgram;

/* deferred semantic diagnostic (recorded by the parser, reported by sema) */
void c17_defer_semantic(const CTok *tok, DiagnosticCategory cat, const CTok *related,
                        const char *related_msg, const char *fmt, ...);
void c17_flush_deferred(void);

CProgram *c17_parse(CTok *tok);
/* every symbol declared while parsing, in declaration order (for --dump-symbols) */
CObj **c17_parse_symbols(int *count);
bool c17_sema(CProgram *prog);
void c17_dump_ast(CProgram *prog, FILE *out);
void c17_dump_symbols(CProgram *prog, FILE *out);
void c17_dump_tokens(CTok *tok, FILE *out);
int64_t c17_const_eval(CNode *node, bool *ok);
void c17_add_type(CNode *node);
CNode *c17_new_cast(CNode *expr, CType *ty);

/* ---------- typed student IR ---------- */
struct C17IRModule;
struct C17IRModule *c17_irgen(CProgram *prog);
void c17_ir_dump(struct C17IRModule *m, FILE *out);
int c17_ir_validate(struct C17IRModule *m, char *err, size_t cap);
char *c17_lower_llvm(struct C17IRModule *m);

/* ---------- entry point used by the driver ---------- */
struct CompilerOptions;
int c17_driver_run(const struct CompilerOptions *opts, SourceFile *source, DiagnosticBag *bag);

#endif
