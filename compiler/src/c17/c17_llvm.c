/*
 * c17_llvm.c — Extended C mode: lower the typed student IR to textual LLVM IR
 * (phase 6 input for llc). Opaque pointers (LLVM >= 15).
 */
#include "c17_ir.h"

#include "compiler.h"

#include <stdlib.h>
#include <string.h>

static C17Buf B;
static int g_aux;

static bool is_float_ty(const char *t) { return !strcmp(t, "float") || !strcmp(t, "double"); }

static const char *fconst_text(double v, const char *ty) {
  double d = !strcmp(ty, "float") ? (double)(float)v : v;
  uint64_t bits;
  memcpy(&bits, &d, 8);
  return c17_fmt("0x%016llX", (unsigned long long)bits);
}

static const char *val(IRV v) {
  switch (v.k) {
  case V_CONST:
    if (!strcmp(v.ty, "ptr")) return v.i == 0 ? "null" : c17_fmt("inttoptr (i64 %lld to ptr)", (long long)v.i);
    if (is_float_ty(v.ty)) return fconst_text((double)v.i, v.ty);
    return c17_fmt("%lld", (long long)v.i);
  case V_FCONST: return fconst_text(v.f, v.ty);
  case V_NULL: return "null";
  case V_TEMP: return c17_fmt("%%t%d", v.id);
  case V_LOCAL: return c17_fmt("%%%s", v.name);
  case V_GLOBAL: return c17_fmt("@\"%s\"", v.name);
  case V_ARG: return c17_fmt("%%arg%d", v.id);
  default: return "undef";
  }
}

static const char *zero_text(const char *ty) {
  if (!strcmp(ty, "ptr")) return "null";
  if (is_float_ty(ty)) return "0.0";
  return "0";
}

static void sig_type(C17Buf *b, IRSig *s) {
  c17_buf_printf(b, "%s (", s->ret);
  for (int i = 0; i < s->nparams; i++) c17_buf_printf(b, "%s%s", i ? ", " : "", s->params[i]);
  if (s->variadic) c17_buf_printf(b, "%s...", s->nparams ? ", " : "");
  c17_buf_puts(b, ")");
}

static void lower_ins(IRIns *i) {
  switch (i->op) {
  case I_ALLOCA:
    c17_buf_printf(&B, "  %%%s = alloca [%lld x i8], align %d\n", i->name, (long long)i->size, i->align);
    break;
  case I_LOAD:
    c17_buf_printf(&B, "  %s = load %s, ptr %s\n", val(i->dest), i->ty, val(i->a));
    break;
  case I_STORE:
    c17_buf_printf(&B, "  store %s %s, ptr %s\n", i->ty, val(i->a), val(i->b));
    break;
  case I_BIN:
    c17_buf_printf(&B, "  %s = %s %s %s, %s\n", val(i->dest), i->name, i->ty, val(i->a), val(i->b));
    break;
  case I_CMP: {
    int id = ++g_aux;
    const char *kind = is_float_ty(i->ty) ? "fcmp" : "icmp";
    c17_buf_printf(&B, "  %%c%d = %s %s %s %s, %s\n", id, kind, i->name, i->ty, val(i->a), val(i->b));
    c17_buf_printf(&B, "  %s = zext i1 %%c%d to i32\n", val(i->dest), id);
    break;
  }
  case I_CAST:
    c17_buf_printf(&B, "  %s = %s %s %s to %s\n", val(i->dest), i->name, i->ty, val(i->a), i->ty2);
    break;
  case I_FNEG:
    c17_buf_printf(&B, "  %s = fneg %s %s\n", val(i->dest), i->ty, val(i->a));
    break;
  case I_PTRADD:
    c17_buf_printf(&B, "  %s = getelementptr i8, ptr %s, i64 %s\n", val(i->dest), val(i->a), val(i->b));
    break;
  case I_CALL: {
    IRSig *s = i->sig;
    c17_buf_puts(&B, "  ");
    if (i->dest.k != V_NONE) c17_buf_printf(&B, "%s = ", val(i->dest));
    c17_buf_puts(&B, "call ");
    if (s->variadic || i->callee.k != V_GLOBAL) {
      sig_type(&B, s);
    } else {
      c17_buf_puts(&B, s->ret);
    }
    c17_buf_printf(&B, " %s(", val(i->callee));
    for (int a = 0; a < i->nargs; a++) {
      const char *ext = a < s->nparams && s->pext ? s->pext[a] : NULL;
      c17_buf_printf(&B, "%s%s%s%s %s", a ? ", " : "", i->args[a].ty, ext ? " " : "", ext ? ext : "", val(i->args[a]));
    }
    c17_buf_puts(&B, ")\n");
    break;
  }
  case I_MEMCPY:
    c17_buf_printf(&B, "  call void @llvm.memcpy.p0.p0.i64(ptr %s, ptr %s, i64 %lld, i1 false)\n", val(i->a), val(i->b),
                   (long long)i->size);
    break;
  case I_MEMSET:
    c17_buf_printf(&B, "  call void @llvm.memset.p0.i64(ptr %s, i8 0, i64 %lld, i1 false)\n", val(i->a), (long long)i->size);
    break;
  case I_JMP:
    c17_buf_printf(&B, "  br label %%\"%s\"\n", i->l1);
    break;
  case I_BR: {
    int id = ++g_aux;
    const char *ty = i->a.ty;
    if (is_float_ty(ty)) {
      c17_buf_printf(&B, "  %%b%d = fcmp une %s %s, %s\n", id, ty, val(i->a), zero_text(ty));
    } else {
      c17_buf_printf(&B, "  %%b%d = icmp ne %s %s, %s\n", id, ty, val(i->a), zero_text(ty));
    }
    c17_buf_printf(&B, "  br i1 %%b%d, label %%\"%s\", label %%\"%s\"\n", id, i->l1, i->l2);
    break;
  }
  case I_RET:
    if (!strcmp(i->ty, "void")) c17_buf_puts(&B, "  ret void\n");
    else c17_buf_printf(&B, "  ret %s %s\n", i->ty, i->a.k == V_NONE ? zero_text(i->ty) : val(i->a));
    break;
  case I_UNREACHABLE:
    c17_buf_puts(&B, "  unreachable\n");
    break;
  }
}

static void str_bytes(const unsigned char *s, int len) {
  c17_buf_puts(&B, "c\"");
  for (int i = 0; i < len; i++) {
    unsigned char c = s[i];
    if (c >= 32 && c < 127 && c != '"' && c != '\\') {
      char ch = (char)c;
      c17_buf_putn(&B, &ch, 1);
    } else {
      c17_buf_printf(&B, "\\%02X", c);
    }
  }
  c17_buf_puts(&B, "\"");
}

static void lower_global(IRGlobal *g) {
  if (g->is_extern) {
    c17_buf_printf(&B, "@\"%s\" = external global i8\n", g->name);
    return;
  }
  const char *link = g->is_static ? "internal " : "";
  int size = g->size;
  if (g->nrelocs == 0) {
    bool zero = true;
    for (int i = 0; i < size && zero; i++) zero = g->bytes[i] == 0;
    c17_buf_printf(&B, "@\"%s\" = %sglobal [%d x i8] ", g->name, link, size);
    if (zero) c17_buf_puts(&B, "zeroinitializer");
    else str_bytes(g->bytes, size);
    c17_buf_printf(&B, ", align %d\n", g->align);
    return;
  }
  /* packed struct of byte runs and pointers */
  C17Buf ty = {0}, init = {0};
  c17_buf_puts(&ty, "<{ ");
  c17_buf_puts(&init, "<{ ");
  int pos = 0, first = 1;
  /* relocations sorted by offset */
  for (int a = 0; a < g->nrelocs; a++) {
    for (int b = a + 1; b < g->nrelocs; b++) {
      if (g->relocs[b].offset < g->relocs[a].offset) {
        IRReloc t = g->relocs[a];
        g->relocs[a] = g->relocs[b];
        g->relocs[b] = t;
      }
    }
  }
  for (int r = 0; r <= g->nrelocs; r++) {
    int end = r < g->nrelocs ? g->relocs[r].offset : size;
    if (end > pos) {
      c17_buf_printf(&ty, "%s[%d x i8]", first ? "" : ", ", end - pos);
      c17_buf_printf(&init, "%s[%d x i8] ", first ? "" : ", ", end - pos);
      C17Buf save = B;
      B = init;
      str_bytes(g->bytes + pos, end - pos);
      init = B;
      B = save;
      first = 0;
      pos = end;
    }
    if (r < g->nrelocs) {
      IRReloc *rl = &g->relocs[r];
      c17_buf_printf(&ty, "%sptr", first ? "" : ", ");
      if (rl->addend) {
        c17_buf_printf(&init, "%sptr getelementptr (i8, ptr @\"%s\", i64 %lld)", first ? "" : ", ", rl->sym, (long long)rl->addend);
      } else {
        c17_buf_printf(&init, "%sptr @\"%s\"", first ? "" : ", ", rl->sym);
      }
      first = 0;
      pos += 8;
    }
  }
  c17_buf_puts(&ty, " }>");
  c17_buf_puts(&init, " }>");
  c17_buf_printf(&B, "@\"%s\" = %sglobal %s %s, align %d\n", g->name, link, ty.data, init.data + 0, g->align);
  free(ty.data);
  free(init.data);
}

static void sig_params_decl(IRSig *s, bool with_names) {
  c17_buf_puts(&B, "(");
  for (int i = 0; i < s->nparams; i++) {
    const char *ext = s->pext ? s->pext[i] : NULL;
    c17_buf_printf(&B, "%s%s%s%s", i ? ", " : "", s->params[i], ext ? " " : "", ext ? ext : "");
    if (with_names) c17_buf_printf(&B, " %%arg%d", i);
  }
  if (s->variadic) c17_buf_printf(&B, "%s...", s->nparams ? ", " : "");
  c17_buf_puts(&B, ")");
}

char *c17_lower_llvm(struct C17IRModule *m) {
  memset(&B, 0, sizeof(B));
  c17_buf_puts(&B, "; Generated by cminorcc (Extended C mode)\n");
  c17_buf_puts(&B, "source_filename = \"cminor-c17\"\n");
  c17_buf_printf(&B, "target triple = \"%s\"\n\n", CMINOR_TARGET_TRIPLE);
  for (int i = 0; i < m->nstrs; i++) {
    c17_buf_printf(&B, "@\".str.%d\" = private unnamed_addr constant [%d x i8] ", m->strs[i].id, m->strs[i].len);
    str_bytes((const unsigned char *)m->strs[i].bytes, m->strs[i].len);
    c17_buf_puts(&B, ", align 1\n");
  }
  for (int i = 0; i < m->nglobals; i++) lower_global(m->globals[i]);
  c17_buf_puts(&B, "\n");
  for (int i = 0; i < m->nexterns; i++) {
    bool defined = false;
    for (int f = 0; f < m->nfns; f++) defined |= !strcmp(m->fns[f]->name, m->externs[i].name);
    if (defined) continue;
    IRSig *s = m->externs[i].sig;
    c17_buf_printf(&B, "declare %s%s%s @\"%s\"", s->rext ? s->rext : "", s->rext ? " " : "", s->ret, m->externs[i].name);
    sig_params_decl(s, false);
    c17_buf_puts(&B, "\n");
  }
  if (m->uses_memcpy) c17_buf_puts(&B, "declare void @llvm.memcpy.p0.p0.i64(ptr, ptr, i64, i1)\n");
  if (m->uses_memset) c17_buf_puts(&B, "declare void @llvm.memset.p0.i64(ptr, i8, i64, i1)\n");
  c17_buf_puts(&B, "\n");
  for (int f = 0; f < m->nfns; f++) {
    IRFn *fn = m->fns[f];
    g_aux = 0;
    IRSig *s = fn->sig;
    c17_buf_printf(&B, "define %s%s%s%s @\"%s\"", fn->is_static ? "internal " : "", s->rext ? s->rext : "",
                   s->rext ? " " : "", s->ret, fn->name);
    sig_params_decl(s, true);
    c17_buf_puts(&B, " {\n");
    for (int b = 0; b < fn->nblocks; b++) {
      c17_buf_printf(&B, "\"%s\":\n", fn->blocks[b].label);
      for (int i = 0; i < fn->blocks[b].n; i++) lower_ins(&fn->blocks[b].ins[i]);
    }
    c17_buf_puts(&B, "}\n\n");
  }
  char *out = c17_strdup(B.data);
  free(B.data);
  memset(&B, 0, sizeof(B));
  return out;
}
