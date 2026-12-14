/*
 * process.c — Run external tools on Linux (posix_spawn with fork/exec fallback).
 */

#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif

#include "process.h"

#ifndef _WIN32

#include <errno.h>
#include <fcntl.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

static void *xrealloc(void *ptr, size_t n) {
  void *p = realloc(ptr, n);
  if (!p && n != 0) {
    abort();
  }
  return p;
}

static int capture_fd(int fd, char **out_data, size_t *out_len) {
  *out_data = NULL;
  *out_len = 0;

  size_t cap = 4096;
  size_t len = 0;
  char *buf = malloc(cap);
  if (!buf) {
    return -1;
  }

  for (;;) {
    if (len == cap) {
      cap *= 2;
      buf = xrealloc(buf, cap);
    }
    ssize_t n = read(fd, buf + len, cap - len);
    if (n < 0) {
      if (errno == EINTR) {
        continue;
      }
      free(buf);
      return -1;
    }
    if (n == 0) {
      break;
    }
    len += (size_t)n;
  }

  char *final_buf = xrealloc(buf, len + 1);
  final_buf[len] = '\0';
  *out_data = final_buf;
  *out_len = len;
  return 0;
}

static int close_quiet(int fd) {
  if (fd < 0) {
    return 0;
  }
  return close(fd);
}

static int process_run_posix(char *const argv[], bool capture, ProcessOutput *out) {
  int stdout_pipe[2] = {-1, -1};
  int stderr_pipe[2] = {-1, -1};
  pid_t pid;
  posix_spawn_file_actions_t actions;

  if (capture) {
    if (pipe(stdout_pipe) != 0 || pipe(stderr_pipe) != 0) {
      return -1;
    }
  }

  posix_spawn_file_actions_init(&actions);
  if (capture) {
    posix_spawn_file_actions_addclose(&actions, stdout_pipe[0]);
    posix_spawn_file_actions_addclose(&actions, stderr_pipe[0]);
    posix_spawn_file_actions_adddup2(&actions, stdout_pipe[1], STDOUT_FILENO);
    posix_spawn_file_actions_adddup2(&actions, stderr_pipe[1], STDERR_FILENO);
    posix_spawn_file_actions_addclose(&actions, stdout_pipe[1]);
    posix_spawn_file_actions_addclose(&actions, stderr_pipe[1]);
  }

  int spawn_rc = posix_spawnp(&pid, argv[0], &actions, NULL, argv, environ);
  posix_spawn_file_actions_destroy(&actions);

  if (capture) {
    close_quiet(stdout_pipe[1]);
    close_quiet(stderr_pipe[1]);
  }

  if (spawn_rc != 0) {
    close_quiet(stdout_pipe[0]);
    close_quiet(stderr_pipe[0]);
    (void)spawn_rc;
    return -1;
  }

  if (capture) {
    if (capture_fd(stdout_pipe[0], &out->stdout_data, &out->stdout_len) != 0) {
      close_quiet(stderr_pipe[0]);
      return -1;
    }
    if (capture_fd(stderr_pipe[0], &out->stderr_data, &out->stderr_len) != 0) {
      return -1;
    }
    close_quiet(stdout_pipe[0]);
    close_quiet(stderr_pipe[0]);
  }

  int status = 0;
  if (waitpid(pid, &status, 0) < 0) {
    return -1;
  }
  if (WIFEXITED(status)) {
    out->exit_code = WEXITSTATUS(status);
  } else if (WIFSIGNALED(status)) {
    out->exit_code = 128 + WTERMSIG(status);
  } else {
    out->exit_code = -1;
  }
  return 0;
}

static int process_run_fork(char *const argv[], bool capture, ProcessOutput *out) {
  int stdout_pipe[2] = {-1, -1};
  int stderr_pipe[2] = {-1, -1};

  if (capture) {
    if (pipe(stdout_pipe) != 0 || pipe(stderr_pipe) != 0) {
      return -1;
    }
  }

  pid_t pid = fork();
  if (pid < 0) {
    close_quiet(stdout_pipe[0]);
    close_quiet(stdout_pipe[1]);
    close_quiet(stderr_pipe[0]);
    close_quiet(stderr_pipe[1]);
    return -1;
  }

  if (pid == 0) {
    if (capture) {
      dup2(stdout_pipe[1], STDOUT_FILENO);
      dup2(stderr_pipe[1], STDERR_FILENO);
      close_quiet(stdout_pipe[0]);
      close_quiet(stdout_pipe[1]);
      close_quiet(stderr_pipe[0]);
      close_quiet(stderr_pipe[1]);
    }
    execvp(argv[0], argv);
    _exit(127);
  }

  if (capture) {
    close_quiet(stdout_pipe[1]);
    close_quiet(stderr_pipe[1]);
    if (capture_fd(stdout_pipe[0], &out->stdout_data, &out->stdout_len) != 0) {
      close_quiet(stderr_pipe[0]);
      return -1;
    }
    if (capture_fd(stderr_pipe[0], &out->stderr_data, &out->stderr_len) != 0) {
      return -1;
    }
    close_quiet(stdout_pipe[0]);
    close_quiet(stderr_pipe[0]);
  }

  int status = 0;
  if (waitpid(pid, &status, 0) < 0) {
    return -1;
  }
  if (WIFEXITED(status)) {
    out->exit_code = WEXITSTATUS(status);
  } else if (WIFSIGNALED(status)) {
    out->exit_code = 128 + WTERMSIG(status);
  } else {
    out->exit_code = -1;
  }
  return 0;
}

int process_run(char *const argv[], bool capture, ProcessOutput *out) {
  if (!argv || !argv[0] || !out) {
    return -1;
  }

  memset(out, 0, sizeof(*out));
  out->exit_code = -1;

#if defined(_POSIX_SPAWN) && _POSIX_SPAWN > 0
  return process_run_posix(argv, capture, out);
#else
  return process_run_fork(argv, capture, out);
#endif
}

void process_output_free(ProcessOutput *out) {
  if (!out) {
    return;
  }
  free(out->stdout_data);
  free(out->stderr_data);
  memset(out, 0, sizeof(*out));
}

#else /* _WIN32 */

#include <stdlib.h>
#include <string.h>
#include <windows.h>

typedef struct PipeReader {
  HANDLE handle;
  char *data;
  size_t len;
  int failed;
} PipeReader;

static DWORD WINAPI pipe_reader_thread(LPVOID arg) {
  PipeReader *r = (PipeReader *)arg;
  size_t cap = 4096;
  r->data = malloc(cap);
  r->len = 0;
  if (!r->data) {
    r->failed = 1;
    return 1;
  }
  for (;;) {
    if (r->len + 1 >= cap) {
      char *grown = realloc(r->data, cap * 2);
      if (!grown) {
        r->failed = 1;
        break;
      }
      r->data = grown;
      cap *= 2;
    }
    DWORD n = 0;
    if (!ReadFile(r->handle, r->data + r->len, (DWORD)(cap - r->len - 1), &n, NULL) || n == 0) {
      break; /* EOF or broken pipe once the child exits */
    }
    r->len += n;
  }
  r->data[r->len] = '\0';
  return 0;
}

/* Append one argument to a command line using MSVCRT quoting rules. */
static int append_quoted_arg(char **buf, size_t *len, size_t *cap, const char *arg) {
  size_t need = *len + strlen(arg) * 2 + 4;
  if (need > *cap) {
    size_t ncap = need * 2;
    char *grown = realloc(*buf, ncap);
    if (!grown) {
      return -1;
    }
    *buf = grown;
    *cap = ncap;
  }
  char *b = *buf;
  if (*len > 0) {
    b[(*len)++] = ' ';
  }
  int needs_quotes = arg[0] == '\0' || strpbrk(arg, " \t\n\v\"") != NULL;
  if (!needs_quotes) {
    memcpy(b + *len, arg, strlen(arg));
    *len += strlen(arg);
    b[*len] = '\0';
    return 0;
  }
  b[(*len)++] = '"';
  for (const char *p = arg;; p++) {
    size_t backslashes = 0;
    while (*p == '\\') {
      backslashes++;
      p++;
    }
    if (*p == '\0') {
      for (size_t i = 0; i < backslashes * 2; i++) b[(*len)++] = '\\';
      break;
    }
    if (*p == '"') {
      for (size_t i = 0; i < backslashes * 2 + 1; i++) b[(*len)++] = '\\';
    } else {
      for (size_t i = 0; i < backslashes; i++) b[(*len)++] = '\\';
    }
    b[(*len)++] = *p;
  }
  b[(*len)++] = '"';
  b[*len] = '\0';
  return 0;
}

int process_run(char *const argv[], bool capture, ProcessOutput *out) {
  if (!argv || !argv[0] || !out) {
    return -1;
  }
  memset(out, 0, sizeof(*out));
  out->exit_code = -1;

  size_t cap = 256, len = 0;
  char *cmdline = malloc(cap);
  if (!cmdline) {
    return -1;
  }
  cmdline[0] = '\0';
  for (size_t i = 0; argv[i]; i++) {
    if (append_quoted_arg(&cmdline, &len, &cap, argv[i]) != 0) {
      free(cmdline);
      return -1;
    }
  }

  SECURITY_ATTRIBUTES sa = {sizeof(sa), NULL, TRUE};
  HANDLE out_r = NULL, out_w = NULL, err_r = NULL, err_w = NULL;
  STARTUPINFOA si;
  PROCESS_INFORMATION pi;
  memset(&si, 0, sizeof(si));
  memset(&pi, 0, sizeof(pi));
  si.cb = sizeof(si);

  if (capture) {
    if (!CreatePipe(&out_r, &out_w, &sa, 0) || !CreatePipe(&err_r, &err_w, &sa, 0)) {
      free(cmdline);
      return -1;
    }
    SetHandleInformation(out_r, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(err_r, HANDLE_FLAG_INHERIT, 0);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    si.hStdOutput = out_w;
    si.hStdError = err_w;
  }

  /* lpApplicationName NULL => argv[0] is searched on PATH (".exe" implied). */
  BOOL ok = CreateProcessA(NULL, cmdline, NULL, NULL, capture ? TRUE : FALSE, 0, NULL, NULL, &si, &pi);
  free(cmdline);
  if (capture) {
    CloseHandle(out_w);
    CloseHandle(err_w);
  }
  if (!ok) {
    if (capture) {
      CloseHandle(out_r);
      CloseHandle(err_r);
    }
    return -1;
  }

  int rc = 0;
  if (capture) {
    PipeReader ro = {out_r, NULL, 0, 0};
    PipeReader re = {err_r, NULL, 0, 0};
    HANDLE t = CreateThread(NULL, 0, pipe_reader_thread, &re, 0, NULL);
    pipe_reader_thread(&ro);
    if (t) {
      WaitForSingleObject(t, INFINITE);
      CloseHandle(t);
    } else {
      pipe_reader_thread(&re);
    }
    CloseHandle(out_r);
    CloseHandle(err_r);
    out->stdout_data = ro.data;
    out->stdout_len = ro.len;
    out->stderr_data = re.data;
    out->stderr_len = re.len;
    if (ro.failed || re.failed) {
      rc = -1;
    }
  }

  WaitForSingleObject(pi.hProcess, INFINITE);
  DWORD code = 0;
  if (GetExitCodeProcess(pi.hProcess, &code)) {
    out->exit_code = (int)code;
  } else {
    rc = -1;
  }
  CloseHandle(pi.hProcess);
  CloseHandle(pi.hThread);
  return rc;
}

void process_output_free(ProcessOutput *out) {
  if (!out) {
    return;
  }
  free(out->stdout_data);
  free(out->stderr_data);
  memset(out, 0, sizeof(*out));
}

#endif /* _WIN32 */