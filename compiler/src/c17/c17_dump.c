/*
 * c17_dump.c — Extended C mode stage dumps (--dump-tokens, --dump-ast,
 * --dump-symbols). Formats match the C Minor dumps so the Studio parsers
 * (backend/src/compiler/parsers) read both modes.
 */
#include "c17.h"

#include <stdlib.h>
#include <string.h>

/* ---------------------------------------------------------------- tokens */

static void put_escaped_tabs(FILE *out, const char *s, int len) {
  for (int i = 0; i < len; i++) {
    fputc(s[i] == '\t' ? ' ' : s[i], out);
  }
}

void c17_dump_tokens(CTok *tok, FILE *out) {
  CTok *t = tok;
  for (; t && t->kind != CT_EOF; t = t->next) {
    if (!t->from_main) continue;
    const char *kind;
    switch (t->kind) {
    case CT_KEYWORD: kind = "KEYWORD"; break;
    case CT_IDENT: kind = "IDENT"; break;
    case CT_STR: kind = "STRING_LIT"; break;
    case CT_NUM:
      kind = t->is_char ? "CHAR_LIT" : (t->ty && ty_is_flonum(t->ty)) ? "FLOAT_LIT" : "INT_LIT";
      break;
    default: kind = "PUNCT"; break;
    }
    fprintf(out, "%d:%d\t%s\t", t->line, t->col, kind);
    if (t->kind == CT_NUM && !t->is_char && !(t->ty && ty_is_flonum(t->ty))) {
      if (t->ty && t->ty->is_unsigned) fprintf(out, "%llu", (unsigned long long)t->ival);
      else fprintf(out, "%lld", (long long)t->ival);
    } else {
      put_escaped_tabs(out, t->text, t->len);
    }
    fputc('\n', out);
  }
  if (t) fprintf(out, "%d:%d\tEOF\n", t->line, t->col);
}

/* ------------------------------------------------------------------- AST */

static void indent(FILE *out, int depth) {
  for (int i = 0; i < depth; i++) fputs("  ", out);
}

static void loc(FILE *out, const CTok *t) {
  fprintf(out, " @%d:%d\n", t ? t->line : 0, t ? t->col : 0);
}

static const char *binop_name(CNodeKind k) {
  switch (k) {
  case ND_ADD: return "+";
  case ND_SUB: return "-";
  case ND_MUL: return "*";
  case ND_DIV: return "/";
  case ND_MOD: return "%";
  case ND_SHL: return "<<";
  case ND_SHR: return ">>";
  case ND_BITAND: return "&";
  case ND_BITOR: return "|";
  case ND_BITXOR: return "^";
  case ND_EQ: return "==";
  case ND_NE: return "!=";
  case ND_LT: return "<";
  case ND_LE: return "<=";
  case ND_LOGAND: return "&&";
  case ND_LOGOR: return "||";
  default: return NULL;
  }
}

static void type_suffix_label(FILE *out, const CNode *n) {
  if (n->ty) fprintf(out, " : %s", ty_str(n->ty));
}

static void print_escaped(FILE *out, const char *s, int len) {
  fputc('"', out);
  for (int i = 0; i < len; i++) {
    unsigned char c = (unsigned char)s[i];
    if (c == '\n') fputs("\\n", out);
    else if (c == '\t') fputs("\\t", out);
    else if (c == '"') fputs("\\\"", out);
    else if (c == '\\') fputs("\\\\", out);
    else if (c < 32 || c >= 127) fprintf(out, "\\x%02x", c);
    else fputc(c, out);
  }
  fputc('"', out);
}

static void dump_node(FILE *out, CNode *n, int depth);

static void dump_list(FILE *out, CNode *n, int depth) {
  for (; n; n = n->next) dump_node(out, n, depth);
}

static void dump_labeled(FILE *out, const char *label, CNode *n, int depth) {
  if (!n) return;
  indent(out, depth);
  fputs(label, out);
  loc(out, n->tok);
  dump_node(out, n, depth + 1);
}

static void dump_decl(FILE *out, CNode *n, int depth, bool top) {
  CObj *v = n->var;
  indent(out, depth);
  if (v && v->kind == OBJ_FUNC) {
    fprintf(out, "FunctionDecl %s", ty_str(n->func_ty ? n->func_ty : v->ty));
    fprintf(out, " %s", v->name);
    loc(out, n->tok);
    return;
  }
  fprintf(out, "%s %s %s", top ? "GlobalDecl" : "LocalDecl", v ? ty_str(v->ty) : "?",
          v ? v->name : "?");
  if (v && v->is_static) fputs(" static", out);
  loc(out, n->tok);
  if (n->rhs) dump_node(out, n->rhs, depth + 1);
}

static void dump_node(FILE *out, CNode *n, int depth) {
  if (!n) return;
  const char *bop = binop_name(n->kind);
  if (bop) {
    indent(out, depth);
    fprintf(out, "Binary %s", bop);
    type_suffix_label(out, n);
    loc(out, n->tok);
    dump_node(out, n->lhs, depth + 1);
    dump_node(out, n->rhs, depth + 1);
    return;
  }
  switch (n->kind) {
  case ND_NUM:
    indent(out, depth);
    if (n->ty && ty_is_flonum(n->ty)) {
      fprintf(out, "FloatLit %.17g", n->fval);
    } else if (n->tok && n->tok->kind == CT_NUM && n->tok->is_char) {
      fprintf(out, "IntLit %lld %s", (long long)n->ival, n->tok->text);
    } else if (n->ty && n->ty->is_unsigned) {
      fprintf(out, "IntLit %llu", (unsigned long long)n->ival);
    } else {
      fprintf(out, "IntLit %lld", (long long)n->ival);
    }
    type_suffix_label(out, n);
    loc(out, n->tok);
    return;
  case ND_STR:
    indent(out, depth);
    fputs("StringLit ", out);
    print_escaped(out, n->str, n->str_len > 0 ? n->str_len - 1 : 0);
    loc(out, n->tok);
    return;
  case ND_VAR:
    indent(out, depth);
    fprintf(out, "Var %s", n->var ? n->var->name : n->name ? n->name : "?");
    type_suffix_label(out, n);
    loc(out, n->tok);
    return;
  case ND_NEG:
  case ND_NOT:
  case ND_BITNOT:
  case ND_ADDR:
  case ND_DEREF:
  case ND_PREINC:
  case ND_PREDEC:
  case ND_POSTINC:
  case ND_POSTDEC: {
    static const char *names[] = {"-", "!", "~", "&", "*", "++ (prefix)", "-- (prefix)", "++ (postfix)", "-- (postfix)"};
    int idx = n->kind == ND_NEG ? 0 : n->kind == ND_NOT ? 1 : n->kind == ND_BITNOT ? 2 : n->kind == ND_ADDR ? 3
              : n->kind == ND_DEREF ? 4 : n->kind == ND_PREINC ? 5 : n->kind == ND_PREDEC ? 6
              : n->kind == ND_POSTINC ? 7 : 8;
    indent(out, depth);
    fprintf(out, "Unary %s", names[idx]);
    type_suffix_label(out, n);
    loc(out, n->tok);
    dump_node(out, n->lhs, depth + 1);
    return;
  }
  case ND_ASSIGN: {
    indent(out, depth);
    const char *op = n->op ? binop_name(n->op) : NULL;
    if (op) fprintf(out, "Assign %s=", op);
    else fputs("Assign =", out);
    type_suffix_label(out, n);
    loc(out, n->tok);
    dump_node(out, n->lhs, depth + 1);
    dump_node(out, n->rhs, depth + 1);
    return;
  }
  case ND_COND:
    indent(out, depth);
    fputs("Cond ?:", out);
    type_suffix_label(out, n);
    loc(out, n->tok);
    dump_node(out, n->cond, depth + 1);
    dump_node(out, n->then, depth + 1);
    dump_node(out, n->els, depth + 1);
    return;
  case ND_COMMA:
    indent(out, depth);
    fputs("Comma", out);
    loc(out, n->tok);
    dump_node(out, n->lhs, depth + 1);
    dump_node(out, n->rhs, depth + 1);
    return;
  case ND_CALL:
    indent(out, depth);
    fprintf(out, "Call %s", n->func_name ? n->func_name : "(indirect)");
    type_suffix_label(out, n);
    loc(out, n->tok);
    if (!n->func_name) dump_node(out, n->lhs, depth + 1);
    dump_list(out, n->args, depth + 1);
    return;
  case ND_CAST:
    indent(out, depth);
    fprintf(out, "Cast %s%s", n->ty ? ty_str(n->ty) : "?", n->is_implicit ? " (implicit)" : "");
    loc(out, n->tok);
    dump_node(out, n->lhs, depth + 1);
    return;
  case ND_SIZEOF_EXPR:
  case ND_SIZEOF_TYPE:
    indent(out, depth);
    fputs("SizeOf", out);
    loc(out, n->tok);
    dump_node(out, n->lhs, depth + 1);
    return;
  case ND_INDEX:
    indent(out, depth);
    fputs("Index", out);
    type_suffix_label(out, n);
    loc(out, n->tok);
    dump_node(out, n->lhs, depth + 1);
    dump_node(out, n->rhs, depth + 1);
    return;
  case ND_MEMBER:
    indent(out, depth);
    fprintf(out, "Member %s", n->member && n->member->name ? n->member->name->text : n->name ? n->name : "?");
    type_suffix_label(out, n);
    loc(out, n->tok);
    dump_node(out, n->lhs, depth + 1);
    return;
  case ND_INIT_LIST:
    indent(out, depth);
    fputs("InitList", out);
    loc(out, n->tok);
    for (CNode *e = n->body; e; e = e->next) {
      if (e->init_index >= 0) {
        indent(out, depth + 1);
        fprintf(out, "Designator [%d]", e->init_index);
        loc(out, e->tok);
        dump_node(out, e, depth + 2);
      } else if (e->label) {
        indent(out, depth + 1);
        fprintf(out, "Designator .%s", e->label);
        loc(out, e->tok);
        dump_node(out, e, depth + 2);
      } else {
        dump_node(out, e, depth + 1);
      }
    }
    return;
  case ND_BLOCK:
    indent(out, depth);
    fputs("Block", out);
    loc(out, n->tok);
    dump_list(out, n->body, depth + 1);
    return;
  case ND_DECL:
    dump_decl(out, n, depth, false);
    return;
  case ND_IF:
    indent(out, depth);
    fputs("If", out);
    loc(out, n->tok);
    dump_node(out, n->cond, depth + 1);
    dump_node(out, n->then, depth + 1);
    dump_labeled(out, "Else", n->els, depth + 1);
    return;
  case ND_WHILE:
    indent(out, depth);
    fputs("While", out);
    loc(out, n->tok);
    dump_node(out, n->cond, depth + 1);
    dump_node(out, n->then, depth + 1);
    return;
  case ND_DO:
    indent(out, depth);
    fputs("DoWhile", out);
    loc(out, n->tok);
    dump_node(out, n->then, depth + 1);
    dump_node(out, n->cond, depth + 1);
    return;
  case ND_FOR:
    indent(out, depth);
    fputs("For", out);
    loc(out, n->tok);
    dump_labeled(out, "ForInit", n->init, depth + 1);
    dump_labeled(out, "ForCond", n->cond, depth + 1);
    dump_labeled(out, "ForStep", n->inc, depth + 1);
    dump_node(out, n->then, depth + 1);
    return;
  case ND_SWITCH:
    indent(out, depth);
    fputs("Switch", out);
    loc(out, n->tok);
    dump_node(out, n->cond, depth + 1);
    dump_node(out, n->then, depth + 1);
    return;
  case ND_CASE:
    indent(out, depth);
    fprintf(out, "Case %lld", (long long)n->case_val);
    loc(out, n->tok);
    dump_node(out, n->lhs, depth + 1);
    return;
  case ND_DEFAULT:
    indent(out, depth);
    fputs("Default", out);
    loc(out, n->tok);
    dump_node(out, n->lhs, depth + 1);
    return;
  case ND_RETURN:
    indent(out, depth);
    fputs("Return", out);
    loc(out, n->tok);
    dump_node(out, n->lhs, depth + 1);
    return;
  case ND_BREAK:
    indent(out, depth);
    fputs("Break", out);
    loc(out, n->tok);
    return;
  case ND_CONTINUE:
    indent(out, depth);
    fputs("Continue", out);
    loc(out, n->tok);
    return;
  case ND_GOTO:
    indent(out, depth);
    fprintf(out, "Goto %s", n->label ? n->label : "?");
    loc(out, n->tok);
    return;
  case ND_LABEL:
    indent(out, depth);
    fprintf(out, "Label %s", n->label ? n->label : "?");
    loc(out, n->tok);
    dump_node(out, n->lhs, depth + 1);
    return;
  case ND_EXPR_STMT:
    indent(out, depth);
    fputs("ExprStmt", out);
    loc(out, n->tok);
    dump_node(out, n->lhs, depth + 1);
    return;
  case ND_NULL:
    indent(out, depth);
    fputs("EmptyStmt", out);
    loc(out, n->tok);
    return;
  default:
    indent(out, depth);
    fprintf(out, "Node %d", (int)n->kind);
    loc(out, n->tok);
    return;
  }
}

static void func_label(FILE *out, CObj *fn) {
  CType *ty = fn->ty;
  fprintf(out, "FunctionDef %s %s(", ty_str(ty->ret), fn->name);
  int i = 0;
  for (CType *p = ty->params; p; p = p->next, i++) {
    if (i) fputs(", ", out);
    fputs(ty_str(p), out);
    if (p->name) fprintf(out, " %s", p->name->text);
  }
  if (ty->is_variadic) fputs(i ? ", ..." : "...", out);
  else if (!i) fputs("void", out);
  fputs(")", out);
}

void c17_dump_ast(CProgram *prog, FILE *out) {
  fputs("Program", out);
  fputs(" @1:1\n", out);
  for (CNode *n = prog->ast_top; n; n = n->next) {
    if (n->kind == ND_BLOCK && n->var && n->var->kind == OBJ_FUNC) {
      indent(out, 1);
      func_label(out, n->var);
      loc(out, n->tok);
      indent(out, 2);
      fputs("Block", out);
      loc(out, n->tok);
      dump_list(out, n->body, 3);
    } else if (n->kind == ND_DECL) {
      dump_decl(out, n, 1, true);
    } else {
      dump_node(out, n, 1);
    }
  }
}

/* --------------------------------------------------------------- symbols */

static void signature(C17Buf *b, CType *fn) {
  c17_buf_puts(b, "(");
  int i = 0;
  for (CType *p = fn->params; p; p = p->next, i++) {
    if (i) c17_buf_puts(b, ",");
    c17_buf_puts(b, ty_str_compact(p));
  }
  if (fn->is_variadic) c17_buf_puts(b, i ? ",..." : "...");
  else if (!i && fn->has_proto) c17_buf_puts(b, "void");
  c17_buf_puts(b, ")");
}

void c17_dump_symbols(CProgram *prog, FILE *out) {
  (void)prog;
  int count = 0;
  CObj **syms = c17_parse_symbols(&count);
  fputs("# C17 symbol table\n", out);
  for (int i = 0; i < count; i++) {
    CObj *o = syms[i];
    if (!o->from_main) continue;
    const CTok *at = o->tok;
    switch (o->kind) {
    case OBJ_FUNC: {
      C17Buf b = {0};
      signature(&b, o->ty);
      fprintf(out, "function %s %s %s scope=%d defined=%s @%d:%d\n", ty_str_compact(o->ty->ret), o->name,
              b.data ? b.data : "()", o->scope_depth, o->is_definition ? "true" : "false", at ? at->line : 0,
              at ? at->col : 0);
      free(b.data);
      break;
    }
    case OBJ_VAR: {
      const char *kind = o->is_param ? "param" : o->is_local ? "local" : "global";
      fprintf(out, "%s %s %s scope=%d @%d:%d\n", kind, ty_str_compact(o->ty), o->name, o->scope_depth,
              at ? at->line : 0, at ? at->col : 0);
      break;
    }
    case OBJ_TYPEDEF:
      fprintf(out, "typedef %s %s scope=%d @%d:%d\n", ty_str_compact(o->ty), o->name, o->scope_depth,
              at ? at->line : 0, at ? at->col : 0);
      break;
    case OBJ_ENUMCONST:
      fprintf(out, "enumconst int %s =%lld scope=%d @%d:%d\n", o->name, (long long)o->enum_val, o->scope_depth,
              at ? at->line : 0, at ? at->col : 0);
      break;
    }
  }
  /* library functions the program actually uses (declared in bundled headers) */
  for (int i = 0; i < count; i++) {
    CObj *o = syms[i];
    if (o->from_main || o->kind != OBJ_FUNC || !o->is_used) continue;
    C17Buf b = {0};
    signature(&b, o->ty);
    fprintf(out, "function %s %s %s scope=0 defined=false @0:0\n", ty_str_compact(o->ty->ret), o->name,
            b.data ? b.data : "()");
    free(b.data);
  }
}
