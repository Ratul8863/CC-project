import { spawn } from 'node:child_process';
import { config } from '../config/index.js';

/**
 * Run an executable with structured argv (never shell:true).
 */
export function runProcess(executable, args, options = {}) {
  const {
    cwd,
    timeoutMs = config.compileTimeoutMs,
    maxOutputBytes = config.maxOutputBytes,
    env = process.env,
    input,
    tracker,
  } = options;

  const started = Date.now();

  return new Promise((resolve) => {
    let settled = false;
    let stdout = '';
    let stderr = '';
    let stdoutBytes = 0;
    let stderrBytes = 0;
    let timedOut = false;
    let truncated = false;
    let cancelled = false;

    if (tracker?.cancelled) {
      resolve({
        ok: false,
        exitCode: null,
        signal: null,
        error: 'CANCELLED',
        spawnError: false,
        stdout: '',
        stderr: '',
        durationMs: 0,
        timedOut: false,
        truncated: false,
        cancelled: true,
        argv: [executable, ...args],
      });
      return;
    }

    const child = spawn(executable, args, {
      cwd,
      env,
      shell: false,
      windowsHide: true,
    });

    tracker?.add(child);

    const timer = setTimeout(() => {
      timedOut = true;
      try {
        child.kill('SIGKILL');
      } catch {
        /* ignore */
      }
    }, timeoutMs);

    // Keep output up to the cap (partial chunk included), then keep draining the pipe.
    const append = (which, chunk) => {
      const used = which === 'out' ? stdoutBytes : stderrBytes;
      const room = Math.max(0, maxOutputBytes - used);
      const take = chunk.length <= room ? chunk : chunk.subarray(0, room);
      if (take.length < chunk.length) truncated = true;
      const s = take.toString('utf8');
      if (which === 'out') {
        stdoutBytes += chunk.length;
        stdout += s;
      } else {
        stderrBytes += chunk.length;
        stderr += s;
      }
    };

    child.stdout.on('data', (c) => append('out', c));
    child.stderr.on('data', (c) => append('err', c));

    // A program that exits without reading stdin closes the pipe: ignore EPIPE
    // instead of letting an unhandled 'error' event take the server down.
    child.stdin.on('error', () => {});
    if (input != null) {
      child.stdin.write(input);
      child.stdin.end();
    } else {
      child.stdin.end();
    }

    const finish = (payload) => {
      if (settled) return;
      settled = true;
      clearTimeout(timer);
      tracker?.remove(child);
      resolve({
        ...payload,
        stdout,
        stderr,
        durationMs: Date.now() - started,
        timedOut,
        truncated,
        cancelled: cancelled || Boolean(tracker?.cancelled && !timedOut),
        argv: [executable, ...args],
      });
    };

    child.on('error', (err) => {
      finish({
        ok: false,
        exitCode: null,
        signal: null,
        error: err.code || err.message,
        spawnError: true,
      });
    });

    child.on('close', (code, signal) => {
      if (tracker?.cancelled && !timedOut) {
        cancelled = true;
      }
      finish({
        ok: !timedOut && !cancelled && code === 0,
        exitCode: code,
        signal,
        error: timedOut ? 'TIMEOUT' : cancelled ? 'CANCELLED' : null,
        spawnError: false,
      });
    });
  });
}

export function runCminorcc(args, options = {}) {
  return runProcess(config.cminorccPath, args, options);
}

export function runGcc(args, options = {}) {
  return runProcess(config.gccPath, args, options);
}
