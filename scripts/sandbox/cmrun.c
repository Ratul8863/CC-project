/*
 * cmrun — supervisor used inside the per-job sandbox container.
 *
 *   cmrun <timeout_ms> <status_file> <program> [args...]
 *
 * Runs <program> in its own process group with resource limits (CPU time, file
 * size, no core dumps), kills the whole group with SIGKILL when the wall-clock
 * timeout expires, and writes exactly one line to <status_file>:
 *   "exit N" | "signal N" | "timeout" | "error <msg>"
 * Optional extra limits come from the environment (unset = not applied):
 *   CMRUN_AS_MB   RLIMIT_AS (address space) in MiB  — memory hogs get ENOMEM
 *   CMRUN_NPROC   RLIMIT_NPROC (processes of this uid) — fork bombs get EAGAIN
 * Both are removed from the environment before <program> starts.
 * The program's stdin/stdout/stderr are inherited unchanged. A status file is
 * used because a process exit status alone cannot distinguish "return 139"
 * from "killed by SIGSEGV".
 */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static void write_status(const char *path, const char *text) {
  FILE *f = fopen(path, "w");
  if (!f) return;
  fputs(text, f);
  fputc('\n', f);
  fclose(f);
}

static void env_limit(const char *name, int resource, rlim_t scale) {
  const char *v = getenv(name);
  if (!v || !*v) return;
  char *end = NULL;
  long long n = strtoll(v, &end, 10);
  if (end == v || n <= 0) return;
  struct rlimit lim = {(rlim_t)n * scale, (rlim_t)n * scale};
  setrlimit(resource, &lim);
}

static long long now_ms(void) {
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

int main(int argc, char **argv) {
  if (argc < 4) {
    fprintf(stderr, "usage: cmrun <timeout_ms> <status_file> <program> [args...]\n");
    return 125;
  }
  long timeout_ms = strtol(argv[1], NULL, 10);
  const char *status_path = argv[2];
  if (timeout_ms <= 0) timeout_ms = 5000;

  pid_t pid = fork();
  if (pid < 0) {
    write_status(status_path, "error fork failed");
    return 125;
  }
  if (pid == 0) {
    setpgid(0, 0);
    struct rlimit cpu = {(rlim_t)(timeout_ms / 1000 + 1), (rlim_t)(timeout_ms / 1000 + 2)};
    setrlimit(RLIMIT_CPU, &cpu);
    struct rlimit fsize = {16u << 20, 16u << 20};
    setrlimit(RLIMIT_FSIZE, &fsize);
    struct rlimit core = {0, 0};
    setrlimit(RLIMIT_CORE, &core);
    env_limit("CMRUN_AS_MB", RLIMIT_AS, (rlim_t)1 << 20);
    env_limit("CMRUN_NPROC", RLIMIT_NPROC, 1);
    unsetenv("CMRUN_AS_MB");
    unsetenv("CMRUN_NPROC");
    execv(argv[3], &argv[3]);
    fprintf(stderr, "cmrun: cannot execute %s: %s\n", argv[3], strerror(errno));
    _exit(127);
  }
  setpgid(pid, pid);

  long long deadline = now_ms() + timeout_ms;
  int status = 0;
  for (;;) {
    pid_t r = waitpid(pid, &status, WNOHANG);
    if (r == pid) break;
    if (r < 0 && errno != EINTR) {
      write_status(status_path, "error waitpid failed");
      return 125;
    }
    if (now_ms() >= deadline) {
      kill(-pid, SIGKILL);
      kill(pid, SIGKILL);
      waitpid(pid, &status, 0);
      write_status(status_path, "timeout");
      return 0;
    }
    struct timespec ts = {0, 5 * 1000 * 1000};
    nanosleep(&ts, NULL);
  }
  kill(-pid, SIGKILL); /* reap any background children of the program */
  char buf[64];
  if (WIFEXITED(status)) {
    snprintf(buf, sizeof(buf), "exit %d", WEXITSTATUS(status));
  } else if (WIFSIGNALED(status)) {
    snprintf(buf, sizeof(buf), "signal %d", WTERMSIG(status));
  } else {
    snprintf(buf, sizeof(buf), "error unknown status");
  }
  write_status(status_path, buf);
  return 0;
}
