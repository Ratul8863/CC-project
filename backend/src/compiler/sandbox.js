/**
 * Job executors.
 *
 *  docker: every job gets its own throwaway container from the runner image
 *          (no network, memory/CPU/PID limits, read-only root, tmpfs /tmp, all
 *          capabilities dropped, no-new-privileges, non-root user). The job
 *          directory is the only writable mount. Every toolchain step and the
 *          user program run inside it via `docker exec`; the container is
 *          removed when the job ends, times out or is cancelled.
 *  local:  the toolchain runs on this host. User programs are NOT run unless
 *          ALLOW_UNSANDBOXED_RUN=1 (trusted local development only).
 *
 * All commands use argument arrays (spawn without a shell); file arguments are
 * job-relative names, so no host path is ever interpolated into a command line.
 */
import fs from 'node:fs/promises';
import path from 'node:path';
import crypto from 'node:crypto';
import { config } from '../config/index.js';
import { runProcess } from './processAdapter.js';

const SIGNAL_NAMES = {
  1: 'SIGHUP', 2: 'SIGINT', 3: 'SIGQUIT', 4: 'SIGILL', 5: 'SIGTRAP', 6: 'SIGABRT', 7: 'SIGBUS',
  8: 'SIGFPE', 9: 'SIGKILL', 11: 'SIGSEGV', 13: 'SIGPIPE', 14: 'SIGALRM', 15: 'SIGTERM',
  24: 'SIGXCPU', 25: 'SIGXFSZ', 31: 'SIGSYS',
};

export const SANDBOX_CONTAINER_PREFIX = 'cminor-job-';

/** Pure: the `docker run` argv for a job container (exported for tests). */
export function buildDockerRunArgs({ jobId, hostDir, image = config.runnerImage, sandbox = config.sandbox, jobsVolume = config.jobsVolume }) {
  if (!/^[A-Za-z0-9][A-Za-z0-9_-]*$/.test(jobId)) throw new Error('invalid job id');
  const mount = jobsVolume
    ? `type=volume,src=${jobsVolume},dst=/job,volume-subpath=${jobId}`
    : `type=bind,src=${hostDir},dst=/job`;
  return [
    'run', '-d', '--rm',
    '--name', `${SANDBOX_CONTAINER_PREFIX}${jobId}`,
    '--network', 'none',
    '--memory', `${sandbox.memoryMb}m`,
    '--memory-swap', `${sandbox.memoryMb}m`,
    '--cpus', String(sandbox.cpus),
    '--pids-limit', String(sandbox.pids),
    '--read-only',
    '--tmpfs', `/tmp:rw,exec,nosuid,size=${sandbox.tmpfsMb}m`,
    '--cap-drop', 'ALL',
    '--security-opt', 'no-new-privileges',
    '--user', '10001:10001',
    '--mount', mount,
    '-w', '/job',
    '--label', 'cminor.sandbox=1',
    image,
    'sleep', String(sandbox.containerTtlSec),
  ];
}

/** Pure: argv for running the user program under the cmrun supervisor. */
export function buildDockerExecProgramArgs({ jobId, timeoutMs, statusFile, exe = './program' }) {
  return ['exec', '-i', `${SANDBOX_CONTAINER_PREFIX}${jobId}`, 'cmrun', String(timeoutMs), `/job/${statusFile}`, exe];
}

export function sandboxLimits() {
  return {
    timeoutMs: config.runTimeoutMs,
    memoryMb: config.sandbox.memoryMb,
    pids: config.sandbox.pids,
    cpus: config.sandbox.cpus,
    network: 'none',
    readOnlyRoot: true,
    user: '10001',
  };
}

function infraResult(error, stderr = '') {
  return {
    ok: false, exitCode: null, signal: null, error, spawnError: true,
    stdout: '', stderr, durationMs: 0, timedOut: false, truncated: false, cancelled: false,
  };
}

class DockerExecutor {
  constructor({ jobId, dir, tracker }) {
    this.kind = 'docker';
    this.jobId = jobId;
    this.dir = dir;
    this.tracker = tracker;
    this.name = `${SANDBOX_CONTAINER_PREFIX}${jobId}`;
    this.started = null;
    this.closed = false;
    tracker?.onCancel(() => this.close());
  }

  async start() {
    if (this.started) return this.started;
    this.started = (async () => {
      if (!config.jobsVolume) await fs.chmod(this.dir, 0o777).catch(() => {});
      const r = await runProcess(config.dockerPath, buildDockerRunArgs({ jobId: this.jobId, hostDir: this.dir }), {
        timeoutMs: config.sandbox.startTimeoutMs,
      });
      if (r.exitCode !== 0) {
        return infraResult('SANDBOX_START_FAILED', (r.stderr || r.error || '').trim().slice(0, 500));
      }
      return null;
    })();
    return this.started;
  }

  async exec(cmd, args, { timeoutMs = config.compileTimeoutMs, input, maxOutputBytes } = {}) {
    if (this.closed || this.tracker?.cancelled) {
      return { ...infraResult('CANCELLED'), spawnError: false, cancelled: true };
    }
    const failed = await this.start();
    if (failed) return failed;
    const r = await runProcess(config.dockerPath, ['exec', '-i', this.name, cmd, ...args], {
      timeoutMs,
      input,
      tracker: this.tracker,
      maxOutputBytes,
    });
    if (r.timedOut) {
      // the docker client was killed; make sure the process inside dies too
      await this.close();
    }
    return r;
  }

  cminorcc(args, opts) {
    return this.exec('cminorcc', args, opts);
  }

  cc(args, opts) {
    return this.exec('gcc', args, opts);
  }

  async runProgram(exe, { input = '', timeoutMs = config.runTimeoutMs } = {}) {
    const failed = await this.start();
    if (failed) return failed;
    const statusFile = `.cmrun-${crypto.randomBytes(8).toString('hex')}`;
    const r = await runProcess(
      config.dockerPath,
      buildDockerExecProgramArgs({ jobId: this.jobId, timeoutMs, statusFile, exe: `./${exe}` }),
      { timeoutMs: timeoutMs + 10000, input, tracker: this.tracker, maxOutputBytes: config.runMaxOutputBytes },
    );
    let status = '';
    try {
      status = (await fs.readFile(path.join(this.dir, statusFile), 'utf8')).trim();
      await fs.rm(path.join(this.dir, statusFile), { force: true });
    } catch {
      /* no status: supervisor did not finish (host timeout or cancel) */
    }
    const out = { ...r, nativeExitCode: r.exitCode, exitCode: null, signal: null };
    let m;
    if (status === 'timeout') {
      out.timedOut = true;
      out.signal = 'SIGKILL';
    } else if ((m = status.match(/^exit (\d+)$/))) {
      out.exitCode = Number(m[1]);
    } else if ((m = status.match(/^signal (\d+)$/))) {
      out.signal = SIGNAL_NAMES[Number(m[1])] || `SIG${m[1]}`;
    } else if (!r.timedOut && !r.cancelled) {
      out.spawnError = true;
      out.error = status || r.stderr.trim().slice(0, 300) || 'SANDBOX_RUN_FAILED';
    }
    return out;
  }

  async close() {
    if (this.closed) return;
    this.closed = true;
    if (!this.started) return;
    await this.started;
    await runProcess(config.dockerPath, ['rm', '-f', this.name], { timeoutMs: 20000 });
  }
}

class LocalExecutor {
  constructor({ dir, tracker }) {
    this.kind = 'local';
    this.dir = dir;
    this.tracker = tracker;
  }

  cminorcc(args, opts = {}) {
    return runProcess(config.cminorccPath, args, { cwd: this.dir, tracker: this.tracker, ...opts });
  }

  cc(args, opts = {}) {
    return runProcess(config.gccPath, args, { cwd: this.dir, tracker: this.tracker, ...opts });
  }

  runProgram(exe, { input = '', timeoutMs = config.runTimeoutMs } = {}) {
    return runProcess(path.join(this.dir, exe), [], {
      cwd: this.dir,
      timeoutMs,
      input,
      tracker: this.tracker,
      maxOutputBytes: config.runMaxOutputBytes,
    });
  }

  async close() {}
}

export function createExecutor({ jobId, dir, tracker }) {
  return config.executor === 'docker'
    ? new DockerExecutor({ jobId, dir, tracker })
    : new LocalExecutor({ dir, tracker });
}

export function runEnabled() {
  return config.allowNativeRun && (config.executor === 'docker' || config.allowUnsandboxedRun);
}

/** One-shot command in a throwaway sandbox container (capabilities/health). */
export function runInFreshSandbox(args, timeoutMs = 30000) {
  return runProcess(
    config.dockerPath,
    ['run', '--rm', '--network', 'none', '--read-only', '--cap-drop', 'ALL', '--security-opt', 'no-new-privileges',
      '--memory', '128m', '--pids-limit', '32', config.runnerImage, ...args],
    { timeoutMs },
  );
}
