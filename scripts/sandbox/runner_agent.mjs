/**
 * cminor runner agent — the job server inside the `runner` sidecar (docker-compose).
 *
 * The Studio web container never runs compilers or user programs itself when
 * CMINOR_EXECUTOR=remote: it POSTs each step here. The agent listens only on the
 * internal compose network (no published port, `internal: true` = no egress).
 *
 * POST /exec  {cmd:'cminorcc'|'cc'|'run', args:[...], exe, input(base64), timeoutMs,
 *              maxOutputBytes, files:{name: base64}}
 *   -> {status:'exit N'|'signal N'|'timeout'|'error ...', stdout, stderr,
 *       durationMs, truncated, files:{name: base64}}   (new or changed files only)
 * GET  /health -> {ok, slots, busy}
 *
 * Every request is stateless and isolated:
 *   - a fresh random directory under /work (tmpfs), removed afterwards;
 *   - a dedicated uid/gid from a pool (one uid per in-flight request), so
 *     concurrent jobs cannot read, signal or ptrace each other, and RLIMIT_NPROC
 *     counts only that job's processes;
 *   - every step runs under cmrun (process group, wall-clock kill, RLIMIT_CPU,
 *     RLIMIT_FSIZE, no core) plus RLIMIT_AS and RLIMIT_NPROC;
 *   - argv arrays only (no shell), a minimal environment, file names restricted
 *     to [A-Za-z0-9._-] with no directories;
 *   - when the request ends, every process of that uid is killed (kill -1 run
 *     as that uid) before the uid goes back to the pool.
 * The agent itself runs as container root but with every capability dropped
 * except SETUID/SETGID (see docker-compose.yml), which it needs to start
 * children under the pool uids.
 */
import http from 'node:http';
import os from 'node:os';
import path from 'node:path';
import crypto from 'node:crypto';
import fs from 'node:fs/promises';
import { spawn } from 'node:child_process';

const PORT = Number(process.env.RUNNER_PORT || 8080);
const WORK = process.env.RUNNER_WORK_DIR || '/work';
const CMRUN = process.env.RUNNER_CMRUN || '/opt/cminor/bin/cmrun';
const TOOLS = {
  cminorcc: process.env.RUNNER_CMINORCC || '/opt/cminor/bin/cminorcc',
  cc: process.env.RUNNER_CC || '/usr/bin/gcc',
};
const UID_BASE = Number(process.env.RUNNER_UID_BASE || 20000);
const SLOTS = Math.max(1, Number(process.env.RUNNER_SLOTS || 4));
const PROGRAM_AS_MB = Number(process.env.RUNNER_PROGRAM_AS_MB || 256);
const TOOL_AS_MB = Number(process.env.RUNNER_TOOL_AS_MB || 1024);
const NPROC = Number(process.env.RUNNER_NPROC || 32);
const MAX_TIMEOUT_MS = Number(process.env.RUNNER_MAX_TIMEOUT_MS || 60000);
const MAX_BODY = Number(process.env.RUNNER_MAX_BODY_BYTES || 24 * 1024 * 1024);
const MAX_RETURN = Number(process.env.RUNNER_MAX_RETURN_BYTES || 24 * 1024 * 1024);
const MAX_OUTPUT = Number(process.env.RUNNER_MAX_OUTPUT_BYTES || 1024 * 1024);
const NAME_RE = /^[A-Za-z0-9][A-Za-z0-9._-]{0,127}$/;
const CHILD_ENV = { PATH: '/opt/cminor/bin:/usr/lib/llvm20/bin:/usr/bin:/bin', LANG: 'C', HOME: '/tmp' };

const free = Array.from({ length: SLOTS }, (_, i) => UID_BASE + i);
const waiters = [];
function acquireUid() {
  if (free.length) return Promise.resolve(free.shift());
  return new Promise((resolve) => waiters.push(resolve));
}
function releaseUid(uid) {
  const next = waiters.shift();
  if (next) next(uid);
  else free.push(uid);
}

/** Addresses of this container: requests from them come from user programs, not the backend. */
function localAddresses() {
  const set = new Set(['127.0.0.1', '::1']);
  for (const list of Object.values(os.networkInterfaces())) {
    for (const a of list || []) set.add(a.address);
  }
  return set;
}
function normalizeAddr(a) {
  return String(a || '').replace(/^::ffff:/, '');
}

function spawnAs(uid, file, args, { cwd, env = CHILD_ENV, input, maxOutputBytes = MAX_OUTPUT, killAfterMs }) {
  return new Promise((resolve) => {
    let out = Buffer.alloc(0);
    let err = Buffer.alloc(0);
    let truncated = false;
    const started = Date.now();
    let child;
    try {
      child = spawn(file, args, { cwd, env, uid, gid: uid, shell: false, stdio: ['pipe', 'pipe', 'pipe'] });
    } catch (e) {
      resolve({ code: null, signal: null, error: String(e.message || e), stdout: '', stderr: '', truncated, durationMs: 0 });
      return;
    }
    const keep = (buf, chunk) => {
      const room = Math.max(0, maxOutputBytes - buf.length);
      if (chunk.length > room) truncated = true;
      return room > 0 ? Buffer.concat([buf, chunk.subarray(0, room)]) : buf;
    };
    child.stdout.on('data', (c) => { out = keep(out, c); });
    child.stderr.on('data', (c) => { err = keep(err, c); });
    child.stdin.on('error', () => {});
    if (input && input.length) child.stdin.write(input);
    child.stdin.end();
    // backstop only: cmrun enforces the real wall-clock limit inside the uid
    const timer = killAfterMs ? setTimeout(() => killUid(uid), killAfterMs) : null;
    let error = null;
    child.on('error', (e) => { error = String(e.message || e); });
    // cmrun has finished: anything of this uid still alive (a detached child holding
    // the stdout pipe open) is killed now rather than at the backstop.
    child.on('exit', () => { killUid(uid); });
    child.on('close', (code, signal) => {
      if (timer) clearTimeout(timer);
      resolve({
        code, signal, error,
        stdout: out.toString('utf8'), stderr: err.toString('utf8'),
        truncated, durationMs: Date.now() - started,
      });
    });
  });
}

/** Kill every process owned by uid: kill(-1) run as that uid signals exactly its own processes. */
function killUid(uid) {
  return new Promise((resolve) => {
    try {
      const k = spawn('/bin/kill', ['-9', '-1'], { uid, gid: uid, env: CHILD_ENV, stdio: 'ignore' });
      k.on('error', () => resolve());
      k.on('close', () => resolve());
    } catch {
      resolve();
    }
  });
}

async function snapshot(dir) {
  const map = new Map();
  for (const name of await fs.readdir(dir)) {
    if (!NAME_RE.test(name)) continue;
    try {
      const st = await fs.lstat(path.join(dir, name));
      if (st.isFile()) map.set(name, `${st.size}:${st.mtimeMs}`);
    } catch { /* vanished */ }
  }
  return map;
}

async function runJob(body, uid) {
  const cmd = body.cmd;
  const args = Array.isArray(body.args) ? body.args.map(String) : [];
  const timeoutMs = Math.min(Math.max(Number(body.timeoutMs) || 5000, 100), MAX_TIMEOUT_MS);
  const maxOutputBytes = Math.min(Number(body.maxOutputBytes) || MAX_OUTPUT, MAX_OUTPUT);
  let file;
  let asMb = TOOL_AS_MB;
  if (cmd === 'run') {
    const exe = String(body.exe || '');
    if (!NAME_RE.test(exe)) throw Object.assign(new Error('invalid exe name'), { status: 400 });
    file = `./${exe}`;
    asMb = PROGRAM_AS_MB;
  } else if (Object.hasOwn(TOOLS, cmd)) {
    file = TOOLS[cmd];
  } else {
    throw Object.assign(new Error('unknown cmd'), { status: 400 });
  }
  const files = body.files && typeof body.files === 'object' ? body.files : {};
  for (const name of Object.keys(files)) {
    if (!NAME_RE.test(name)) throw Object.assign(new Error(`invalid file name: ${name}`), { status: 400 });
  }

  const dir = path.join(WORK, `j-${crypto.randomBytes(16).toString('hex')}`);
  await fs.mkdir(dir, { mode: 0o700 });
  try {
    for (const [name, b64] of Object.entries(files)) {
      const p = path.join(dir, name);
      await fs.writeFile(p, Buffer.from(String(b64), 'base64'), { mode: 0o755 });
    }
    // the pool uid writes outputs here; the 0711 parent keeps the random name unlistable
    await fs.chmod(dir, 0o777);
    const before = await snapshot(dir);
    const statusName = `.cmrun-${crypto.randomBytes(8).toString('hex')}`;
    const env = { ...CHILD_ENV, TMPDIR: dir, CMRUN_AS_MB: String(asMb), CMRUN_NPROC: String(NPROC) };
    if (cmd === 'run') {
      // user programs may write only to /tmp and existing /dev files (Landlock in cmrun):
      // their job directory, and so the artifacts sent back, stay as the toolchain left them
      Object.assign(env, { TMPDIR: '/tmp', CMRUN_WRITABLE: '/tmp', CMRUN_WRITE_DEVS: '1' });
    }
    const r = await spawnAs(uid, CMRUN, [String(timeoutMs), path.join(dir, statusName), file, ...args], {
      cwd: dir,
      env,
      input: body.input ? Buffer.from(String(body.input), 'base64') : null,
      maxOutputBytes,
      killAfterMs: timeoutMs + 5000,
    });
    await killUid(uid); /* background children that left the process group */
    let status = '';
    try {
      status = (await fs.readFile(path.join(dir, statusName), 'utf8')).trim();
    } catch {
      status = r.error ? `error ${r.error}` : 'error supervisor produced no status';
    }
    const after = await snapshot(dir);
    const back = {};
    let total = 0;
    for (const [name, sig] of after) {
      if (name === statusName || before.get(name) === sig) continue;
      const data = await fs.readFile(path.join(dir, name)).catch(() => null);
      if (!data) continue;
      total += data.length;
      if (total > MAX_RETURN) break;
      back[name] = data.toString('base64');
    }
    return { status, stdout: r.stdout, stderr: r.stderr, durationMs: r.durationMs, truncated: r.truncated, files: back };
  } finally {
    await killUid(uid);
    // files the program created belong to the pool uid: delete them as that uid
    await spawnAs(uid, '/bin/rm', ['-rf', '--', ...(await fs.readdir(dir).catch(() => [])).map((n) => path.join(dir, n))], {
      cwd: '/', killAfterMs: 10000,
    });
    await fs.rm(dir, { recursive: true, force: true }).catch(() => {});
  }
}

function send(res, status, obj) {
  const data = Buffer.from(JSON.stringify(obj));
  res.writeHead(status, { 'content-type': 'application/json', 'content-length': data.length });
  res.end(data);
}

const server = http.createServer(async (req, res) => {
  if (req.method === 'GET' && req.url === '/health') {
    send(res, 200, { ok: true, slots: SLOTS, busy: SLOTS - free.length, waiting: waiters.length });
    return;
  }
  // user programs share this network namespace: they must not be able to submit jobs
  if (localAddresses().has(normalizeAddr(req.socket.remoteAddress))) {
    send(res, 403, { error: 'requests from inside the runner are refused' });
    return;
  }
  if (req.method !== 'POST' || req.url !== '/exec') {
    send(res, 404, { error: 'not found' });
    return;
  }
  const chunks = [];
  let size = 0;
  for await (const c of req) {
    size += c.length;
    if (size > MAX_BODY) {
      send(res, 413, { error: 'request too large' });
      req.destroy();
      return;
    }
    chunks.push(c);
  }
  let body;
  try {
    body = JSON.parse(Buffer.concat(chunks).toString('utf8'));
  } catch {
    send(res, 400, { error: 'invalid json' });
    return;
  }
  const uid = await acquireUid();
  try {
    send(res, 200, await runJob(body, uid));
  } catch (e) {
    send(res, e.status || 500, { error: String(e.message || e) });
  } finally {
    releaseUid(uid);
  }
});

await fs.mkdir(WORK, { recursive: true });
await fs.chmod(WORK, 0o711);
server.listen(PORT, '0.0.0.0', () => {
  console.log(`cminor runner agent on :${PORT} (${SLOTS} slots, uids ${UID_BASE}-${UID_BASE + SLOTS - 1}, program AS ${PROGRAM_AS_MB} MiB, nproc ${NPROC})`);
});
const stop = () => server.close(() => process.exit(0));
process.on('SIGTERM', stop);
process.on('SIGINT', stop);
