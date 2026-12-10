/*
 * process.h — Run external programs (llc, gcc) on Linux.
 *
 * Uses posix_spawn when available, with fork/exec fallback.  Not intended for
 * Windows hosts — the compiler targets Linux x86-64 for course demos.
 */
#ifndef CMINOR_PROCESS_H
#define CMINOR_PROCESS_H

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct ProcessOutput {
  char *stdout_data;
  char *stderr_data;
  size_t stdout_len;
  size_t stderr_len;
  int exit_code;
} ProcessOutput;

/*
 * Run argv[0] with a NULL-terminated argv.  When capture is true, stdout and
 * stderr are collected (may be large — intended for short tool output).
 *
 * Returns 0 if the process could be started and reaped; -1 on spawn/wait error.
 * exit_code is set when wait succeeds regardless of return value semantics.
 */
int process_run(char *const argv[], bool capture, ProcessOutput *out);

void process_output_free(ProcessOutput *out);

#ifdef __cplusplus
}
#endif

#endif /* CMINOR_PROCESS_H */