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

int process_run(char *const argv[], bool capture, ProcessOutput *out) {
  (void)argv;
  (void)capture;
  if (out) {
    memset(out, 0, sizeof(*out));
    out->exit_code = -1;
  }
  return -1;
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