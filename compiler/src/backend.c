/*
 * backend.c — Invoke llc to produce GNU assembly from LLVM IR text.
 */

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "backend.h"

#include "compiler.h"
#include "process.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

static char *xstrdup(const char *s) {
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

char *backend_find_tool(const char *name) {
  if (!name || !name[0]) {
    return NULL;
  }

  const char *path_env = getenv("PATH");
  if (!path_env) {
    return NULL;
  }

#ifdef _WIN32
  const char *suffixes[] = {".exe", ""};
#else
  const char *suffixes[] = {""};
#endif

  char *path_copy = xstrdup(path_env);
#ifdef _WIN32
  for (char *dir = strtok(path_copy, ";"); dir; dir = strtok(NULL, ";")) {
#else
  char *save = NULL;
  for (char *dir = strtok_r(path_copy, ":", &save); dir; dir = strtok_r(NULL, ":", &save)) {
#endif
    for (size_t s = 0; s < sizeof(suffixes) / sizeof(suffixes[0]); s++) {
      char candidate[4096];
      snprintf(candidate, sizeof(candidate), "%s/%s%s", dir, name, suffixes[s]);
#ifdef _WIN32
      if (GetFileAttributesA(candidate) != INVALID_FILE_ATTRIBUTES) {
        free(path_copy);
        return xstrdup(candidate);
      }
#else
      if (access(candidate, X_OK) == 0) {
        free(path_copy);
        return xstrdup(candidate);
      }
#endif
    }
  }
  free(path_copy);
  return NULL;
}

char *backend_llvm_version(void) {
  char *llc = backend_find_tool("llc");
  if (!llc) {
    llc = backend_find_tool("llc19");
  }
#ifndef _WIN32
  if (!llc && access("/usr/lib/llvm19/bin/llc", X_OK) == 0) {
    llc = xstrdup("/usr/lib/llvm19/bin/llc");
  }
#endif
  if (!llc) {
    return xstrdup("not installed");
  }

  char *argv[] = {llc, "--version", NULL};
  ProcessOutput out = {0};
  if (process_run(argv, true, &out) != 0) {
    free(llc);
    return xstrdup("error invoking llc");
  }

  char *result = NULL;
  if (out.stdout_data) {
    char *line = strtok(out.stdout_data, "\n");
    while (line) {
      if (strstr(line, "LLVM version") || strstr(line, "llc")) {
        result = xstrdup(line);
        break;
      }
      line = strtok(NULL, "\n");
    }
    if (!result && out.stdout_data[0]) {
      result = xstrdup(out.stdout_data);
    }
  }
  process_output_free(&out);
  free(llc);
  return result ? result : xstrdup("unknown");
}

static int write_file(const char *path, const char *text) {
  FILE *f = fopen(path, "wb");
  if (!f) {
    return -1;
  }
  size_t n = strlen(text);
  if (fwrite(text, 1, n, f) != n) {
    fclose(f);
    return -1;
  }
  fclose(f);
  return 0;
}

static int read_file_bytes(const char *path, unsigned char **out, size_t *out_len) {
  FILE *f = fopen(path, "rb");
  if (!f) {
    return -1;
  }
  if (fseek(f, 0, SEEK_END) != 0) {
    fclose(f);
    return -1;
  }
  long sz = ftell(f);
  if (sz < 0) {
    fclose(f);
    return -1;
  }
  fseek(f, 0, SEEK_SET);
  unsigned char *buf = malloc((size_t)sz);
  if (!buf && sz > 0) {
    fclose(f);
    return -1;
  }
  if (sz > 0 && fread(buf, 1, (size_t)sz, f) != (size_t)sz) {
    free(buf);
    fclose(f);
    return -1;
  }
  fclose(f);
  *out = buf;
  *out_len = (size_t)sz;
  return 0;
}

static int write_file_bytes(const char *path, const unsigned char *data, size_t len) {
  FILE *f = fopen(path, "wb");
  if (!f) {
    return -1;
  }
  if (len && fwrite(data, 1, len, f) != len) {
    fclose(f);
    return -1;
  }
  fclose(f);
  return 0;
}

int backend_llc_emit_asm(const char *ll_text, const char *out_s_path, DiagnosticBag *bag) {
  if (!ll_text || !out_s_path) {
    if (bag) {
      diag_error(bag, DIAG_BACKEND_ERROR, "invalid backend arguments", NULL, 0, 0);
    }
    return -1;
  }

  char *llc = NULL;
  const char *llc_override = getenv("CMINOR_LLC");
  if (llc_override && llc_override[0]) {
    llc = xstrdup(llc_override);
  }
  if (!llc) {
    llc = backend_find_tool("llc");
  }
  if (!llc) {
    llc = backend_find_tool("llc19"); /* Alpine packages llc as llc19 */
  }
#ifndef _WIN32
  if (!llc) {
    /* Common LLVM install prefixes */
    if (access("/usr/lib/llvm19/bin/llc", X_OK) == 0) {
      llc = xstrdup("/usr/lib/llvm19/bin/llc");
    } else if (access("/usr/lib/llvm-19/bin/llc", X_OK) == 0) {
      llc = xstrdup("/usr/lib/llvm-19/bin/llc");
    }
  }
#endif
  if (!llc) {
    if (bag) {
      diag_error(bag, DIAG_BACKEND_ERROR,
                 "llc not found on PATH; install LLVM and ensure llc is available", NULL, 0, 0);
    }
    return -1;
  }

  unsigned char *existing = NULL;
  size_t existing_len = 0;
  (void)read_file_bytes(out_s_path, &existing, &existing_len);

#ifdef _WIN32
  char tmp_dir[MAX_PATH];
  char ll_path[MAX_PATH];
  char tmp_s[MAX_PATH];
  char tmp_out[MAX_PATH];
  if (GetTempPathA(sizeof(tmp_dir), tmp_dir) == 0) {
    snprintf(tmp_dir, sizeof(tmp_dir), ".");
  }
  /* Unique per-invocation names: concurrent compiles must never share temp files. */
  if (GetTempFileNameA(tmp_dir, "cml", 0, ll_path) == 0) {
    free(llc);
    free(existing);
    if (bag) {
      diag_error(bag, DIAG_BACKEND_ERROR, "failed to create temporary .ll file", NULL, 0, 0);
    }
    return -1;
  }
  if (GetTempFileNameA(tmp_dir, "cms", 0, tmp_s) == 0) {
    DeleteFileA(ll_path);
    free(llc);
    free(existing);
    if (bag) {
      diag_error(bag, DIAG_BACKEND_ERROR, "failed to create temporary .s file", NULL, 0, 0);
    }
    return -1;
  }
  snprintf(tmp_out, sizeof(tmp_out), "%s.tmp", out_s_path);
#else
  char ll_path[] = "/tmp/cminorccXXXXXX.ll";
  char tmp_s[] = "/tmp/cminorccXXXXXX.s";
  char tmp_out[4096];
  int fd = mkstemps(ll_path, 3);
  if (fd < 0) {
    free(llc);
    free(existing);
    if (bag) {
      diag_error(bag, DIAG_BACKEND_ERROR, "failed to create temporary .ll file", NULL, 0, 0);
    }
    return -1;
  }
  close(fd);
  int fd_s = mkstemps(tmp_s, 2);
  if (fd_s < 0) {
    unlink(ll_path);
    free(llc);
    free(existing);
    if (bag) {
      diag_error(bag, DIAG_BACKEND_ERROR, "failed to create temporary .s file", NULL, 0, 0);
    }
    return -1;
  }
  close(fd_s);
  snprintf(tmp_out, sizeof(tmp_out), "%s.tmp", out_s_path);
#endif

  int rc = -1;
  if (write_file(ll_path, ll_text) != 0) {
    if (bag) {
      diag_error(bag, DIAG_BACKEND_ERROR, "failed to write temporary LLVM IR file", NULL, 0, 0);
    }
    goto cleanup;
  }

  char *argv[] = {llc,
                  "-O0",
                  "-mtriple=" CMINOR_TARGET_TRIPLE,
                  "-march=x86-64",
                  "-filetype=asm",
                  ll_path,
                  "-o",
                  tmp_s,
                  NULL};
  ProcessOutput pout = {0};
  if (process_run(argv, true, &pout) != 0 || pout.exit_code != 0) {
    char msg[512];
    snprintf(msg, sizeof(msg), "llc failed (exit %d)%s%s", pout.exit_code,
             pout.stderr_data && pout.stderr_data[0] ? ": " : "",
             pout.stderr_data && pout.stderr_data[0] ? pout.stderr_data : "");
    if (bag) {
      diag_error(bag, DIAG_BACKEND_ERROR, msg, NULL, 0, 0);
    }
    process_output_free(&pout);
    if (existing) {
      (void)write_file_bytes(out_s_path, existing, existing_len);
    }
    goto cleanup;
  }
  process_output_free(&pout);

  unsigned char *asm_bytes = NULL;
  size_t asm_len = 0;
  if (read_file_bytes(tmp_s, &asm_bytes, &asm_len) != 0) {
    if (bag) {
      diag_error(bag, DIAG_BACKEND_ERROR, "failed to read assembly output from llc", NULL, 0, 0);
    }
    if (existing) {
      (void)write_file_bytes(out_s_path, existing, existing_len);
    }
    goto cleanup;
  }

  if (write_file_bytes(tmp_out, asm_bytes, asm_len) != 0) {
    free(asm_bytes);
    if (bag) {
      diag_error(bag, DIAG_IO_ERROR, "failed to write assembly output file", out_s_path, 0, 0);
    }
    if (existing) {
      (void)write_file_bytes(out_s_path, existing, existing_len);
    }
    goto cleanup;
  }
  free(asm_bytes);

#ifndef _WIN32
  if (rename(tmp_out, out_s_path) != 0) {
    if (bag) {
      diag_error(bag, DIAG_IO_ERROR, "failed to replace output assembly file", out_s_path, 0, 0);
    }
    unlink(tmp_out);
    if (existing) {
      (void)write_file_bytes(out_s_path, existing, existing_len);
    }
    goto cleanup;
  }
#else
  if (MoveFileExA(tmp_out, out_s_path, MOVEFILE_REPLACE_EXISTING) == 0) {
    if (bag) {
      diag_error(bag, DIAG_IO_ERROR, "failed to replace output assembly file", out_s_path, 0, 0);
    }
    if (existing) {
      (void)write_file_bytes(out_s_path, existing, existing_len);
    }
    goto cleanup;
  }
#endif

  rc = 0;

cleanup:
#ifndef _WIN32
  unlink(ll_path);
  unlink(tmp_s);
#else
  DeleteFileA(ll_path);
  DeleteFileA(tmp_s);
  DeleteFileA(tmp_out);
#endif
  free(existing);
  free(llc);
  return rc;
}