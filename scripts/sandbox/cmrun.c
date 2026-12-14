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
 *   CMRUN_WRITABLE  colon-separated directories the program may write to
 *                   (e.g. "/tmp"); everything else becomes read-only for the
 *                   program via Linux Landlock (unprivileged LSM). If Landlock
 *                   is unavailable the run is refused ("error ...") rather than
 *                   started without the restriction.
 *   CMRUN_WRITE_DEVS "1": also allow writing existing files under /dev
 *                   (/dev/null, /dev/tty ...)
 * All are removed from the environment before <program> starts.
 * The program's stdin/stdout/stderr are inherited unchanged. A status file is
 * used because a process exit status alone cannot distinguish "return 139"
 * from "killed by SIGSEGV".
 */
#define _GNU_SOURCE /* syscall(), O_PATH */
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <sys/syscall.h>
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


/* ---- Landlock (raw syscalls: no libc wrapper / header dependency) ---- */
#ifndef __NR_landlock_create_ruleset
#define __NR_landlock_create_ruleset 444
#define __NR_landlock_add_rule 445
#define __NR_landlock_restrict_self 446
#endif
#define LL_CREATE_RULESET_VERSION (1U << 0)
#define LL_RULE_PATH_BENEATH 1
#define LL_WRITE_FILE (1ULL << 1)
#define LL_REMOVE_DIR (1ULL << 4)
#define LL_REMOVE_FILE (1ULL << 5)
#define LL_MAKE_CHAR (1ULL << 6)
#define LL_MAKE_DIR (1ULL << 7)
#define LL_MAKE_REG (1ULL << 8)
#define LL_MAKE_SOCK (1ULL << 9)
#define LL_MAKE_FIFO (1ULL << 10)
#define LL_MAKE_BLOCK (1ULL << 11)
#define LL_MAKE_SYM (1ULL << 12)
#define LL_REFER (1ULL << 13)
#define LL_TRUNCATE (1ULL << 14)

struct ll_ruleset_attr { uint64_t handled_access_fs; };
struct ll_path_beneath_attr { uint64_t allowed_access; int32_t parent_fd; } __attribute__((packed));

static int ll_allow(int ruleset, const char *dir, uint64_t access) {
  int fd = open(dir, O_PATH | O_CLOEXEC);
  if (fd < 0) return -1;
  struct ll_path_beneath_attr pb = {access, fd};
  long r = syscall(__NR_landlock_add_rule, ruleset, LL_RULE_PATH_BENEATH, &pb, 0);
  close(fd);
  return r < 0 ? -1 : 0;
}

/* Returns 0 when the calling process can now write only beneath the listed
 * directories; -1 (with *why set) when that could not be guaranteed. */
static int restrict_writes(const char *dirs, int write_devs, const char **why) {
  long abi = syscall(__NR_landlock_create_ruleset, NULL, 0, LL_CREATE_RULESET_VERSION);
  if (abi < 1) { *why = "landlock unavailable"; return -1; }
  uint64_t handled = LL_WRITE_FILE | LL_REMOVE_DIR | LL_REMOVE_FILE | LL_MAKE_CHAR | LL_MAKE_DIR |
                     LL_MAKE_REG | LL_MAKE_SOCK | LL_MAKE_FIFO | LL_MAKE_BLOCK | LL_MAKE_SYM;
  if (abi >= 2) handled |= LL_REFER;
  if (abi >= 3) handled |= LL_TRUNCATE;
  struct ll_ruleset_attr attr = {handled};
  int rs = (int)syscall(__NR_landlock_create_ruleset, &attr, sizeof(attr), 0);
  if (rs < 0) { *why = "landlock ruleset failed"; return -1; }
  char buf[512];
  snprintf(buf, sizeof(buf), "%s", dirs);
  for (char *save = NULL, *d = strtok_r(buf, ":", &save); d; d = strtok_r(NULL, ":", &save)) {
    if (*d && ll_allow(rs, d, handled) != 0) { *why = "landlock rule failed"; close(rs); return -1; }
  }
  if (write_devs && ll_allow(rs, "/dev", LL_WRITE_FILE | (abi >= 3 ? LL_TRUNCATE : 0)) != 0) {
    *why = "landlock /dev rule failed"; close(rs); return -1;
  }
  /* no_new_privs is required unless CAP_SYS_ADMIN; the container already sets it */
  if (syscall(__NR_landlock_restrict_self, rs, 0) != 0) { *why = "landlock restrict failed"; close(rs); return -1; }
  close(rs);
  return 0;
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

  const char *writable = getenv("CMRUN_WRITABLE");
  const char *wd = getenv("CMRUN_WRITE_DEVS");
  int write_devs = wd && strcmp(wd, "1") == 0;
  int ll_pipe[2];
  if (pipe(ll_pipe) != 0) {
    write_status(status_path, "error pipe failed");
    return 125;
  }
  fcntl(ll_pipe[1], F_SETFD, FD_CLOEXEC);

  pid_t pid = fork();
  if (pid < 0) {
    write_status(status_path, "error fork failed");
    return 125;
  }
  if (pid == 0) {
    close(ll_pipe[0]);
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
    unsetenv("CMRUN_WRITABLE");
    unsetenv("CMRUN_WRITE_DEVS");
    if (writable && *writable) {
      const char *why = NULL;
      if (restrict_writes(writable, write_devs, &why) != 0) {
        /* tell the parent; never run the program without the restriction */
        (void)!write(ll_pipe[1], why, strlen(why));
        _exit(126);
      }
    }
    close(ll_pipe[1]);
    execv(argv[3], &argv[3]);
    fprintf(stderr, "cmrun: cannot execute %s: %s\n", argv[3], strerror(errno));
    _exit(127);
  }
  setpgid(pid, pid);

  long long deadline = now_ms() + timeout_ms;
  /* the child closes its end just before exec; any bytes mean setup failed */
  close(ll_pipe[1]);
  char why[128];
  ssize_t nwhy;
  do {
    nwhy = read(ll_pipe[0], why, sizeof(why) - 1);
  } while (nwhy < 0 && errno == EINTR);
  close(ll_pipe[0]);
  if (nwhy > 0) {
    why[nwhy] = 0;
    waitpid(pid, NULL, 0);
    char msg[160];
    snprintf(msg, sizeof(msg), "error %s", why);
    write_status(status_path, msg);
    return 125;
  }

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
