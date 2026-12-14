import fs from 'node:fs/promises';
import path from 'node:path';
import { v4 as uuidv4 } from 'uuid';
import { config } from '../config/index.js';
import { runCminorcc, runGcc, runProcess } from '../compiler/processAdapter.js';
import { createProcessTracker } from '../compiler/processTracker.js';
import {
  createExecutor,
  runEnabled,
  runInFreshSandbox,
  sandboxLimits,
} from '../compiler/sandbox.js';
import { parseDiagnostics } from '../compiler/parsers/diagnostics.js';
import { parseTokens } from '../compiler/parsers/tokens.js';
import { parseAst } from '../compiler/parsers/ast.js';
import { parseSymbols } from '../compiler/parsers/symbols.js';
import { parseStudentIr } from '../compiler/parsers/ir.js';
import { ensureJobsRoot, jobDir, setJob, getJob } from './jobStore.js';
import { sha256 } from '../utils/hash.js';
import { AppError } from '../utils/errors.js';

const IS_WINDOWS = process.platform === 'win32';
// Docker jobs always target the SRS reference platform (Linux x86-64 ELF).
const NATIVE_WINDOWS = IS_WINDOWS && config.executor === 'local';
const EXE_NAME = NATIVE_WINDOWS ? 'program.exe' : 'program';
const TARGET_TRIPLE = NATIVE_WINDOWS ? 'x86_64-w64-windows-gnu' : 'x86_64-pc-linux-gnu';

export const LANGS = ['cminor', 'c17'];
const SOURCE_NAME = { cminor: 'input.cm', c17: 'input.c' };

function langArgs(lang) {
  return lang === 'c17' ? ['--lang=c17'] : [];
}

export function validateLang(lang) {
  if (lang === undefined || lang === null || lang === '') return 'cminor';
  if (typeof lang !== 'string' || !LANGS.includes(lang)) {
    throw new AppError(`lang must be one of: ${LANGS.join(', ')}`, { status: 400, code: 'INVALID_LANG' });
  }
  return lang;
}

export function validateStdin(stdin) {
  if (stdin === undefined || stdin === null) return '';
  if (typeof stdin !== 'string') {
    throw new AppError('stdin must be a string', { status: 400, code: 'INVALID_REQUEST' });
  }
  const bytes = Buffer.byteLength(stdin, 'utf8');
  if (bytes > config.maxStdinBytes) {
    throw new AppError(`stdin exceeds max size of ${config.maxStdinBytes} bytes`, {
      status: 400,
      code: 'STDIN_TOO_LARGE',
      details: { bytes, max: config.maxStdinBytes },
    });
  }
  return stdin;
}

const STAGE = {
  pending: 'pending',
  running: 'running',
  passed: 'passed',
  failed: 'failed',
  skipped: 'skipped',
};

let activeJobs = 0;
const waitQueue = [];

async function withConcurrency(fn) {
  if (activeJobs >= config.maxConcurrentJobs) {
    if (waitQueue.length >= config.maxQueue) {
      throw new AppError('Compiler job queue is full', { status: 503, code: 'QUEUE_FULL' });
    }
    await new Promise((resolve, reject) => {
      waitQueue.push({ resolve, reject });
    });
  }
  activeJobs += 1;
  try {
    return await fn();
  } finally {
    activeJobs -= 1;
    const next = waitQueue.shift();
    if (next) next.resolve();
  }
}

function stageRecord(status, extra = {}) {
  return { status, ...extra };
}

function validateSource(source, lang = 'cminor') {
  if (typeof source !== 'string') {
    throw new AppError('source must be a string', { status: 400, code: 'INVALID_REQUEST' });
  }
  const bytes = Buffer.byteLength(source, 'utf8');
  if (bytes === 0) {
    throw new AppError('source must not be empty', { status: 400, code: 'EMPTY_SOURCE' });
  }
  // C Minor keeps the SRS 32 KiB input limit; Extended C matches cminorcc --lang=c17 (256 KiB).
  const max = lang === 'c17' ? config.maxC17SourceBytes : config.maxSourceBytes;
  if (bytes > max) {
    throw new AppError(`source exceeds max size of ${max} bytes`, {
      status: 413,
      code: 'SOURCE_TOO_LARGE',
      details: { bytes, max },
    });
  }
  return bytes;
}

async function writeJobSource(dir, source, lang = 'cminor') {
  await fs.mkdir(dir, { recursive: true });
  const name = SOURCE_NAME[lang];
  await fs.writeFile(path.join(dir, name), source, 'utf8');
  return name; /* job-relative: executors run with the job directory as cwd */
}

async function readTextIfExists(filePath) {
  try {
    return await fs.readFile(filePath, 'utf8');
  } catch {
    return null;
  }
}

async function fileMeta(filePath, type) {
  try {
    const st = await fs.stat(filePath);
    return {
      type,
      name: path.basename(filePath),
      size: st.size,
      available: true,
    };
  } catch {
    return { type, name: path.basename(filePath), size: 0, available: false };
  }
}

let sandboxHealthCache = null;

async function sandboxHealth() {
  if (sandboxHealthCache && Date.now() - sandboxHealthCache.at < 60_000) return sandboxHealthCache.value;
  const checks = {
    cminorcc: { path: `${config.runnerImage}:/opt/cminor/bin/cminorcc`, ok: false },
    llc: { path: `${config.runnerImage}:llc`, ok: false },
    gcc: { path: `${config.runnerImage}:gcc`, ok: false },
  };
  const r = await runInFreshSandbox(['sh', '-c', 'cminorcc --version; llc --version | head -n 2 | tail -n 1; gcc --version | head -n 1']);
  const lines = (r.stdout || '').trim().split(/\r?\n/);
  const ok = r.exitCode === 0;
  checks.cminorcc.ok = ok && /cminorcc/.test(lines[0] || '');
  checks.cminorcc.output = lines[0] || (r.stderr || r.error || '').trim().slice(0, 200);
  checks.llc.ok = ok && /LLVM/i.test(lines[1] || '');
  checks.llc.output = (lines[1] || '').trim();
  checks.gcc.ok = ok && /gcc/i.test(lines[2] || '');
  checks.gcc.output = (lines[2] || '').trim();
  if (!ok) {
    checks.cminorcc.error = `runner image ${config.runnerImage} unavailable: build it with scripts/build_runner.ps1 (or .sh)`;
  }
  sandboxHealthCache = { at: Date.now(), value: checks };
  return checks;
}

function executorInfo() {
  return {
    kind: config.executor,
    setting: config.executorSetting,
    image: config.executor === 'docker' ? config.runnerImage : null,
    runEnabled: runEnabled(),
    limits: sandboxLimits(),
    note:
      config.executor === 'docker'
        ? 'Each job runs in a throwaway container: no network, memory/CPU/PID limits, read-only root, non-root user.'
        : config.executor === 'remote'
          ? 'Jobs run in the runner sidecar: per-job directory and uid, cmrun time/memory/process limits, no network egress, read-only root.'
          : runEnabled()
          ? 'UNSANDBOXED: user programs run directly on this host (ALLOW_UNSANDBOXED_RUN=1). Trusted local use only.'
          : 'Docker is unavailable: compilation runs locally; running user programs is disabled.',
  };
}

export async function getToolchainHealth() {
  if (config.executor === 'docker') {
    const checks = await sandboxHealth();
    const ready = checks.cminorcc.ok;
    return {
      ok: ready,
      status: ready ? 'ready' : 'degraded',
      trustedLocalOnly: config.trustedLocalOnly,
      allowNativeRun: runEnabled(),
      executor: executorInfo(),
      languages: LANGS,
      activeJobs,
      queueDepth: waitQueue.length,
      toolchain: checks,
    };
  }
  const checks = {
    cminorcc: { path: config.cminorccPath, ok: false },
    llc: { path: config.llcPath, ok: false },
    gcc: { path: config.gccPath, ok: false },
  };

  const ver = await runCminorcc(['--version'], { timeoutMs: 5000 });
  checks.cminorcc.ok = ver.exitCode === 0 && !ver.spawnError;
  checks.cminorcc.output = (ver.stdout || ver.stderr || '').trim().slice(0, 200);
  if (ver.spawnError) checks.cminorcc.error = ver.error;

  const llc = await runProcess(config.llcPath, ['--version'], { timeoutMs: 5000 });
  checks.llc.ok = llc.exitCode === 0 && !llc.spawnError;
  checks.llc.output = (llc.stdout || '').split('\n')[0]?.trim() || '';
  if (llc.spawnError) checks.llc.error = llc.error;

  const gcc = await runGcc(['--version'], { timeoutMs: 5000 });
  checks.gcc.ok = gcc.exitCode === 0 && !gcc.spawnError;
  checks.gcc.output = (gcc.stdout || '').split('\n')[0]?.trim() || '';
  if (gcc.spawnError) checks.gcc.error = gcc.error;

  const ready = checks.cminorcc.ok;
  return {
    ok: ready,
    status: ready ? 'ready' : 'degraded',
    trustedLocalOnly: config.trustedLocalOnly,
    allowNativeRun: runEnabled(),
    executor: executorInfo(),
    languages: LANGS,
    activeJobs,
    queueDepth: waitQueue.length,
    toolchain: checks,
  };
}

export async function getCapabilities(lang = 'cminor') {
  const args = [...langArgs(lang), '--capabilities'];
  const r =
    config.executor === 'docker'
      ? await runInFreshSandbox(['cminorcc', ...args])
      : await runCminorcc(args, { timeoutMs: 5000 });
  if (r.spawnError) {
    throw new AppError('cminorcc not available', {
      status: 503,
      code: 'COMPILER_UNAVAILABLE',
      details: { error: r.error },
    });
  }
  const text = (r.stdout || '').trim();
  const map = {};
  for (const line of text.split(/\r?\n/)) {
    const i = line.indexOf(':');
    if (i > 0) map[line.slice(0, i).trim()] = line.slice(i + 1).trim();
  }
  return {
    ok: r.exitCode === 0,
    exitCode: r.exitCode,
    text,
    fields: map,
    raw: text,
    lang,
    languages: LANGS,
    executor: executorInfo(),
  };
}

export function languageNotes(lang) {
  if (lang === 'c17') {
    return {
      stdoutSupported: true,
      stdinSupported: true,
      ioNote:
        'Extended C mode: programs call the real C library (printf, scanf, getchar, putchar, ...). stdin is fed from the input panel; stdout and stderr are captured from the actual run.',
    };
  }
  return {
    stdoutSupported: false,
    stdinSupported: false,
    ioNote:
      'C Minor has no printf/scanf or other I/O builtins. Programs communicate results via the process exit code from main.',
  };
}

const EXAMPLE_META = [
  { id: 'basic', file: 'basic.cm', title: 'Basic program', tags: ['valid', 'intro'] },
  { id: 'arithmetic', file: 'arithmetic.cm', title: 'Arithmetic', tags: ['valid'] },
  { id: 'b1_precedence', file: 'b1_precedence.cm', title: 'Operator precedence', tags: ['valid'] },
  { id: 'conditional', file: 'conditional.cm', title: 'If-else', tags: ['valid', 'control'] },
  { id: 'while_loop', file: 'while_loop.cm', title: 'While loop', tags: ['valid', 'loop'] },
  { id: 'for_loop', file: 'for_loop.cm', title: 'For loop', tags: ['valid', 'loop'] },
  { id: 'functions', file: 'functions.cm', title: 'Functions', tags: ['valid'] },
  { id: 'factorial', file: 'factorial.cm', title: 'Factorial recursion', tags: ['valid', 'recursion'] },
  {
    id: 'mutual_recursion',
    file: 'mutual_recursion.cm',
    title: 'Mutual recursion',
    tags: ['valid', 'recursion'],
  },
  { id: 'p_shadow', file: 'p_shadow.cm', title: 'Scope shadowing', tags: ['valid', 'scope'] },
  {
    id: 'short_circuit',
    file: 'short_circuit.cm',
    title: 'Short-circuit evaluation',
    tags: ['valid', 'logic'],
  },
  { id: 'p_break', file: 'p_break.cm', title: 'Break', tags: ['valid', 'loop'] },
  { id: 'p_continue', file: 'p_continue.cm', title: 'Continue', tags: ['valid', 'loop'] },
  {
    id: 'complete_demo',
    file: 'complete_demo.cm',
    title: 'Complete compiler demonstration',
    tags: ['valid', 'demo'],
  },
  { id: 'p_ifelse', file: 'p_ifelse.cm', title: 'If-else variant', tags: ['valid'] },
  { id: 'p_logic', file: 'p_logic.cm', title: 'Logic operators', tags: ['valid'] },
];

const C17_EXAMPLE_META = [
  { id: 'c17_hello', file: 'c17/hello.c', title: 'Hello, World (printf)', tags: ['valid', 'io'] },
  {
    id: 'c17_sum_scanf',
    file: 'c17/sum_scanf.c',
    title: 'Sum of two numbers (scanf)',
    tags: ['valid', 'io', 'stdin'],
    stdin: '12 30\n',
  },
  {
    id: 'c17_uppercase',
    file: 'c17/uppercase_echo.c',
    title: 'Uppercase echo (getchar/putchar)',
    tags: ['valid', 'io', 'stdin'],
    stdin: 'Hello, compiler!\n',
  },
  { id: 'c17_arrays_pointers', file: 'c17/arrays_pointers.c', title: 'Arrays and pointers', tags: ['valid', 'pointers'] },
  { id: 'c17_struct_typedef', file: 'c17/struct_typedef.c', title: 'Structs and typedef', tags: ['valid', 'struct'] },
  { id: 'c17_strings_malloc', file: 'c17/strings_malloc.c', title: 'Strings and malloc', tags: ['valid', 'memory'] },
];

const ALL_EXAMPLES = [
  ...EXAMPLE_META.map((e) => ({ ...e, lang: 'cminor' })),
  ...C17_EXAMPLE_META.map((e) => ({ ...e, lang: 'c17' })),
];

export async function listExamples() {
  const items = [];
  for (const ex of ALL_EXAMPLES) {
    const full = path.join(config.examplesDir, ex.file);
    try {
      await fs.access(full);
      items.push({ ...ex, available: true });
    } catch {
      items.push({ ...ex, available: false });
    }
  }
  return items;
}

export async function getExample(id) {
  const meta = ALL_EXAMPLES.find((e) => e.id === id);
  if (!meta) {
    throw new AppError('Example not found', { status: 404, code: 'EXAMPLE_NOT_FOUND' });
  }
  const full = path.join(config.examplesDir, meta.file);
  // path traversal guard
  const resolved = path.resolve(full);
  if (!resolved.startsWith(path.resolve(config.examplesDir))) {
    throw new AppError('Invalid example path', { status: 400, code: 'PATH_TRAVERSAL' });
  }
  try {
    const source = await fs.readFile(resolved, 'utf8');
    return { ...meta, source };
  } catch {
    throw new AppError('Example file missing', { status: 404, code: 'EXAMPLE_MISSING' });
  }
}

export async function getTestsSummary() {
  const summaryPath = path.join(config.verificationDir, 'test_summary.json');
  const resultsPath = path.join(config.verificationDir, 'test_results_linux.txt');
  const asanPath = path.join(config.verificationDir, 'test_results_asan_ubuntu.txt');
  const asanSmoke = path.join(config.verificationDir, 'asan_ubuntu_result.txt');

  let summary = null;
  try {
    summary = JSON.parse(await fs.readFile(summaryPath, 'utf8'));
  } catch {
    summary = null;
  }

  const readTail = async (p, n = 20) => {
    try {
      const t = await fs.readFile(p, 'utf8');
      const lines = t.trimEnd().split(/\r?\n/);
      return lines.slice(-n).join('\n');
    } catch {
      return null;
    }
  };

  return {
    recorded: true,
    note: 'Historical verification artifacts from the CLI suite. Not a live re-run.',
    summary,
    evidence: {
      test_summary: summaryPath,
      linux_tail: await readTail(resultsPath),
      asan_tail: await readTail(asanPath),
      asan_smoke: await readTail(asanSmoke, 5),
    },
  };
}

/** Job context: executor + language + job-relative source name. */
function jobContext(job, dir, srcName, lang, tracker) {
  const ex = createExecutor({ jobId: job.jobId, dir, tracker });
  return { job, dir, src: srcName, lang, ex, tracker };
}

function cc(ctx, args, opts = {}) {
  return ctx.ex.cminorcc([...langArgs(ctx.lang), ...args], { timeoutMs: config.compileTimeoutMs, ...opts });
}

async function dumpStage(ctx, flag) {
  return cc(ctx, [flag, ctx.src]);
}

function emptyTimings() {
  return {
    frontendMs: null,
    llvmMs: null,
    assemblyMs: null,
    objectMs: null,
    linkMs: null,
    runMs: null,
    totalMs: 0,
  };
}

function baseJob(source, lang = 'cminor') {
  const jobId = uuidv4();
  return {
    jobId,
    lang,
    sourceHash: sha256(source),
    createdAt: Date.now(),
    compilerVersion: null,
    backend: 'llvm',
    target: TARGET_TRIPLE,
    status: 'running',
    durationMs: 0,
    compilerExit: null,
    runtimeExit: null,
    timings: emptyTimings(),
    stages: {
      source: stageRecord(STAGE.passed),
      lexical: stageRecord(STAGE.pending),
      syntax: stageRecord(STAGE.pending),
      semantic: stageRecord(STAGE.pending),
      student_ir: stageRecord(STAGE.pending),
      llvm_ir: stageRecord(STAGE.pending),
      assembly: stageRecord(STAGE.pending),
      object: stageRecord(STAGE.pending),
      executable: stageRecord(STAGE.pending),
      run: stageRecord(STAGE.skipped),
    },
    tokens: [],
    ast: null,
    symbols: [],
    studentIr: null,
    optimizedIr: null,
    cfg: [],
    llvmIr: null,
    assembly: null,
    diagnostics: [],
    artifacts: [],
    logs: { stdout: '', stderr: '' },
    execution: null,
    sandbox: config.executor,
    languageNotes: languageNotes(lang),
  };
}

function markCancelled(job, timings, started) {
  job.status = 'cancelled';
  job.stages.run = stageRecord(STAGE.failed, { error: 'CANCELLED' });
  job.execution = {
    exitCode: null,
    signal: 'SIGKILL',
    timedOut: false,
    cancelled: true,
    truncated: false,
    durationMs: timings.runMs || 0,
    stdout: job.execution?.stdout || '',
    stderr: job.execution?.stderr || '',
    outcome: 'cancelled',
  };
  job.durationMs = Date.now() - started;
  job.timings.totalMs = job.durationMs;
  return job;
}

async function withJob(source, lang, tracker, fn) {
  validateSource(source, lang);
  return withConcurrency(async () => {
    await ensureJobsRoot();
    const job = baseJob(source, lang);
    const dir = jobDir(job.jobId);
    const srcName = await writeJobSource(dir, source, lang);
    const ctx = jobContext(job, dir, srcName, lang, tracker);
    try {
      return await fn(ctx);
    } finally {
      await ctx.ex.close();
    }
  });
}

function infrastructureError(job, r) {
  job.status = 'infrastructure_error';
  setJob(job.jobId, job);
  return new AppError(
    r.error === 'SANDBOX_START_FAILED' ? 'Sandbox container failed to start' : 'Compiler process failed to start',
    {
      status: 503,
      code: r.error === 'SANDBOX_START_FAILED' ? 'SANDBOX_UNAVAILABLE' : 'COMPILER_UNAVAILABLE',
      details: { jobId: job.jobId, error: r.error, stderr: r.stderr || undefined },
    },
  );
}

export async function checkSource(source, { lang = 'cminor' } = {}) {
  return withJob(source, lang, undefined, async (ctx) => {
    const { job } = ctx;
    const started = Date.now();
    const r = await cc(ctx, ['--check', ctx.src]);
    job.durationMs = Date.now() - started;
    job.compilerExit = r.exitCode;
    job.diagnostics = parseDiagnostics(r.stderr);
    job.logs = { stdout: r.stdout, stderr: r.stderr };
    if (r.spawnError) {
      job.stages.lexical = stageRecord(STAGE.failed, { error: r.error });
      throw infrastructureError(job, r);
    }
    if (r.timedOut) {
      job.status = 'timeout';
      job.stages.lexical = stageRecord(STAGE.failed, { error: 'TIMEOUT' });
    } else if (r.exitCode === 0) {
      job.status = 'ok';
      job.stages.lexical = stageRecord(STAGE.passed);
      job.stages.syntax = stageRecord(STAGE.passed);
      job.stages.semantic = stageRecord(STAGE.passed);
    } else {
      job.status = 'compile_error';
      await failByStageDumps(ctx);
    }
    setJob(job.jobId, job);
    return job;
  });
}

/**
 * Decide which front-end stage failed from real compiler runs: a lexical error makes
 * --dump-tokens fail, a syntax error makes --dump-ast fail, anything later is semantic.
 * (UNSUPPORTED_FEATURE can come from any of the three, so the category alone is ambiguous.)
 */
async function failByStageDumps(ctx, tokensExit) {
  let tokExit = tokensExit;
  if (tokExit === undefined) tokExit = (await dumpStage(ctx, '--dump-tokens')).exitCode;
  let astExit = 1;
  if (tokExit === 0) astExit = (await dumpStage(ctx, '--dump-ast')).exitCode;
  failFromDiagnostics(ctx.job, { tokensOk: tokExit === 0, astOk: astExit === 0 });
}

function dedupeDiagnostics(list) {
  const seen = new Set();
  return list.filter((d) => {
    const k = `${d.line}:${d.column}:${d.category}:${d.message}`;
    if (seen.has(k)) return false;
    seen.add(k);
    return true;
  });
}

function failFromDiagnostics(job, probe) {
  job.diagnostics = dedupeDiagnostics(job.diagnostics);
  const cats = new Set(job.diagnostics.map((d) => d.category));
  const lexFailed = probe ? !probe.tokensOk : [...cats].some((c) => /LEXICAL|UNSUPPORTED_PREPROCESSING|UNSUPPORTED_LINE/.test(c));
  const synFailed = probe ? probe.tokensOk && !probe.astOk : [...cats].some((c) => /SYNTAX/.test(c));
  if (lexFailed) {
    job.stages.lexical = stageRecord(STAGE.failed);
    job.stages.syntax = stageRecord(STAGE.skipped);
    job.stages.semantic = stageRecord(STAGE.skipped);
  } else if (synFailed) {
    job.stages.lexical = stageRecord(STAGE.passed);
    job.stages.syntax = stageRecord(STAGE.failed);
    job.stages.semantic = stageRecord(STAGE.skipped);
  } else {
    job.stages.lexical = stageRecord(STAGE.passed);
    job.stages.syntax = stageRecord(STAGE.passed);
    job.stages.semantic = stageRecord(STAGE.failed);
  }
  job.stages.student_ir = stageRecord(STAGE.skipped);
  job.stages.llvm_ir = stageRecord(STAGE.skipped);
  job.stages.assembly = stageRecord(STAGE.skipped);
  job.stages.object = stageRecord(STAGE.skipped);
  job.stages.executable = stageRecord(STAGE.skipped);
}

export async function analyzeSource(source, { lang = 'cminor' } = {}) {
  return withJob(source, lang, undefined, async (ctx) => {
    const { job } = ctx;
    const started = Date.now();
    const ok = await analyzeSourceInner(ctx);
    if (job.status === 'infrastructure_error') {
      throw infrastructureError(job, ctx.lastInfra || { error: 'COMPILER_UNAVAILABLE' });
    }
    if (ok) {
      job.stages.llvm_ir = stageRecord(STAGE.skipped);
      job.stages.assembly = stageRecord(STAGE.skipped);
      job.stages.object = stageRecord(STAGE.skipped);
      job.stages.executable = stageRecord(STAGE.skipped);
      job.status = 'ok';
    } else if (job.status === 'running') {
      job.status = 'compile_error';
    }
    job.durationMs = Date.now() - started;
    setJob(job.jobId, job);
    return job;
  });
}

/** Front end: check + tokens/AST/symbols/IR dumps. Returns true when IR was produced. */
async function analyzeSourceInner(ctx) {
  const { job, tracker } = ctx;
  const check = await cc(ctx, ['--check', ctx.src]);
  job.diagnostics = parseDiagnostics(check.stderr);
  job.compilerExit = check.exitCode;
  job.logs.stderr += check.stderr || '';
  if (tracker?.cancelled) return false;
  if (check.spawnError) {
    job.status = 'infrastructure_error';
    ctx.lastInfra = check;
    return false;
  }

  const tok = await dumpStage(ctx, '--dump-tokens');
  if (tracker?.cancelled) return false;
  if (tok.exitCode === 0) {
    job.tokens = parseTokens(tok.stdout);
    job.stages.lexical = stageRecord(STAGE.passed, { tokenCount: job.tokens.length });
  } else {
    job.stages.lexical = stageRecord(STAGE.failed);
    job.diagnostics.push(...parseDiagnostics(tok.stderr));
  }

  if (check.exitCode !== 0) {
    await failByStageDumps(ctx, tok.exitCode);
    job.status = 'compile_error';
    return false;
  }

  const astDump = await dumpStage(ctx, '--dump-ast');
  if (tracker?.cancelled) return false;
  job.ast = astDump.exitCode === 0 ? parseAst(astDump.stdout) : null;
  job.stages.syntax = stageRecord(astDump.exitCode === 0 ? STAGE.passed : STAGE.failed);

  const symDump = await dumpStage(ctx, '--dump-symbols');
  if (tracker?.cancelled) return false;
  job.symbols = symDump.exitCode === 0 ? parseSymbols(symDump.stdout) : [];
  job.stages.semantic = stageRecord(symDump.exitCode === 0 ? STAGE.passed : STAGE.failed);

  const irDump = await dumpStage(ctx, '--dump-ir');
  if (tracker?.cancelled) return false;
  if (irDump.exitCode === 0) {
    const parsed = parseStudentIr(irDump.stdout);
    job.studentIr = parsed;
    job.cfg = parsed.cfg;
    job.stages.student_ir = stageRecord(STAGE.passed);
  } else {
    job.stages.student_ir = stageRecord(STAGE.failed);
    job.diagnostics.push(...parseDiagnostics(irDump.stderr));
    return false;
  }

  // Extended C only: the student optimiser's output (cminorcc --dump-opt-ir), shown
  // next to the unoptimised IR. The program itself is still built without --opt.
  // C Minor has no optimiser: optimisation is not part of the C Minor SRS baseline.
  if (ctx.lang === 'c17') {
    const optDump = await dumpStage(ctx, '--dump-opt-ir');
    if (tracker?.cancelled) return false;
    if (optDump.exitCode === 0) {
      const parsed = parseStudentIr(optDump.stdout);
      job.optimizedIr = {
        text: optDump.stdout,
        functions: parsed.functions,
        instructions: parsed.instructions,
        stats: parseOptStats(optDump.stdout),
      };
    } else {
      job.optimizedIr = { error: (optDump.stderr || optDump.error || 'optimizer failed').trim() };
    }
  }
  return true;
}

/** Parse the `# pass <name>: N` / `# instructions: A -> B` header of --dump-opt-ir. */
export function parseOptStats(text) {
  const stats = { passes: [], instructionsBefore: null, instructionsAfter: null, iterations: null };
  for (const raw of String(text || '').split(/\r?\n/)) {
    const line = raw.trim();
    if (!line.startsWith('#')) continue;
    let m = line.match(/^# pass ([\w-]+):\s*(\d+)$/);
    if (m) {
      stats.passes.push({ name: m[1], count: Number(m[2]) });
      continue;
    }
    m = line.match(/^# instructions:\s*(\d+)\s*->\s*(\d+)$/);
    if (m) {
      stats.instructionsBefore = Number(m[1]);
      stats.instructionsAfter = Number(m[2]);
      continue;
    }
    m = line.match(/^# iterations:\s*(\d+)$/);
    if (m) stats.iterations = Number(m[1]);
  }
  return stats;
}

// Windows reports a 32-bit process exit code and crashes as NTSTATUS exceptions.
// Present both the way the SRS reference target (Linux x86-64) does: exit status
// modulo 256, and hardware faults as signals. The raw code is kept as nativeExitCode.
const NTSTATUS_SIGNALS = {
  0xc0000005: 'SIGSEGV', // access violation
  0xc00000fd: 'SIGSEGV', // stack overflow
  0xc0000094: 'SIGFPE', // integer divide by zero
  0xc0000095: 'SIGFPE', // integer overflow (INT_MIN / -1)
  0xc000001d: 'SIGILL', // illegal instruction
  0x80000003: 'SIGTRAP', // breakpoint
  0xc0000409: 'SIGABRT', // fail-fast / stack buffer overrun
};

function normalizeNativeExit(run) {
  if (!NATIVE_WINDOWS || typeof run.exitCode !== 'number') return;
  const raw = run.exitCode >>> 0;
  run.nativeExitCode = raw;
  const sig = NTSTATUS_SIGNALS[raw];
  if (sig) {
    run.signal = sig;
    run.exitCode = null;
  } else {
    run.exitCode = raw & 0xff;
  }
}

function skipBackend(job, failedStage) {
  const order = ['llvm_ir', 'assembly', 'object', 'executable', 'run'];
  let skip = false;
  for (const s of order) {
    if (s === failedStage) {
      skip = true;
      continue;
    }
    if (skip) job.stages[s] = stageRecord(STAGE.skipped);
  }
}

/**
 * Back end: student LLVM IR -> llc .s -> object -> executable. Returns true when an
 * executable was produced. Sets job.status on failure.
 */
async function buildBackend(ctx, { emitExecutable = true, timings = null } = {}) {
  const { job, dir, tracker } = ctx;
  const time = async (key, fn) => {
    const t0 = Date.now();
    const r = await fn();
    if (timings) timings[key] = Date.now() - t0;
    return r;
  };

  job.stages.llvm_ir = stageRecord(STAGE.running);
  const ll = await time('llvmMs', () => cc(ctx, ['--emit-backend-ir', ctx.src, '-o', 'output.ll']));
  if (tracker?.cancelled) return false;
  if (ll.exitCode !== 0 || ll.spawnError) {
    job.stages.llvm_ir = stageRecord(STAGE.failed);
    job.diagnostics.push(...parseDiagnostics(ll.stderr));
    skipBackend(job, 'llvm_ir');
    job.status = ll.spawnError ? 'infrastructure_error' : 'compile_error';
    job.compilerExit = ll.exitCode;
    return false;
  }
  job.llvmIr = await readTextIfExists(path.join(dir, 'output.ll'));
  job.stages.llvm_ir = stageRecord(STAGE.passed);
  job.artifacts.push(await fileMeta(path.join(dir, 'output.ll'), 'llvm_ir'));

  job.stages.assembly = stageRecord(STAGE.running);
  const asm = await time('assemblyMs', () => cc(ctx, [ctx.src, '-o', 'output.s']));
  job.compilerExit = asm.exitCode;
  job.logs.stderr += asm.stderr || '';
  if (tracker?.cancelled) return false;
  if (asm.exitCode !== 0 || asm.spawnError) {
    job.stages.assembly = stageRecord(STAGE.failed);
    job.diagnostics.push(...parseDiagnostics(asm.stderr));
    job.assembly = await readTextIfExists(path.join(dir, 'output.s'));
    if (job.assembly) job.artifacts.push(await fileMeta(path.join(dir, 'output.s'), 'assembly'));
    skipBackend(job, 'assembly');
    job.status = asm.spawnError ? 'infrastructure_error' : 'compile_error';
    return false;
  }
  job.assembly = await readTextIfExists(path.join(dir, 'output.s'));
  job.stages.assembly = stageRecord(STAGE.passed);
  job.artifacts.push(await fileMeta(path.join(dir, 'output.s'), 'assembly'));

  if (!emitExecutable) return true;

  job.stages.object = stageRecord(STAGE.running);
  const obj = await time('objectMs', () => ctx.ex.cc(['-c', 'output.s', '-o', 'output.o']));
  if (tracker?.cancelled) return false;
  if (obj.exitCode !== 0 || obj.spawnError) {
    job.stages.object = stageRecord(STAGE.failed, { error: obj.stderr || obj.error });
    job.stages.executable = stageRecord(STAGE.skipped);
    job.stages.run = stageRecord(STAGE.skipped);
    job.status = 'link_error';
    return false;
  }
  job.stages.object = stageRecord(STAGE.passed);
  job.artifacts.push(await fileMeta(path.join(dir, 'output.o'), 'object'));

  job.stages.executable = stageRecord(STAGE.running);
  // Extended C programs may call <math.h>; link libm. C Minor links no library (EXT-010).
  const linkArgs = ['-no-pie', 'output.o', '-o', EXE_NAME, ...(ctx.lang === 'c17' ? ['-lm'] : [])];
  const link = await time('linkMs', () => ctx.ex.cc(linkArgs));
  if (tracker?.cancelled) return false;
  if (link.exitCode !== 0 || link.spawnError) {
    job.stages.executable = stageRecord(STAGE.failed, { error: link.stderr || link.error });
    job.stages.run = stageRecord(STAGE.skipped);
    job.status = 'link_error';
    return false;
  }
  job.stages.executable = stageRecord(STAGE.passed);
  job.artifacts.push(await fileMeta(path.join(dir, EXE_NAME), 'executable'));
  return true;
}

export async function compileSource(source, { emitExecutable = true, lang = 'cminor' } = {}) {
  return withJob(source, lang, undefined, async (ctx) => {
    const { job } = ctx;
    const started = Date.now();
    const analyzed = await analyzeSourceInner(ctx);
    if (job.status === 'infrastructure_error') {
      throw infrastructureError(job, ctx.lastInfra || { error: 'COMPILER_UNAVAILABLE' });
    }
    if (analyzed === true && (await buildBackend(ctx, { emitExecutable, timings: job.timings }))) {
      job.status = 'ok';
    } else if (job.status === 'running') {
      job.status = 'compile_error';
    }
    job.durationMs = Date.now() - started;
    setJob(job.jobId, job);
    return job;
  });
}

export async function runSource(source, { tracker, lang = 'cminor', stdin = '' } = {}) {
  if (!runEnabled()) {
    throw new AppError(
      config.allowNativeRun
        ? 'Running programs requires the Docker sandbox (Docker is unavailable). Set ALLOW_UNSANDBOXED_RUN=1 only on a trusted machine.'
        : 'Native execution is disabled',
      { status: 403, code: 'RUN_DISABLED' },
    );
  }
  const procTracker = tracker || createProcessTracker();

  return withJob(source, lang, procTracker, async (ctx) => {
    const { job } = ctx;
    const started = Date.now();
    const timings = job.timings;
    setJob(job.jobId, job);

    const tFront = Date.now();
    const okFront = await analyzeSourceInner(ctx);
    timings.frontendMs = Date.now() - tFront;
    if (procTracker.cancelled) {
      setJob(job.jobId, markCancelled(job, timings, started));
      return job;
    }
    if (job.status === 'infrastructure_error') {
      throw infrastructureError(job, ctx.lastInfra || { error: 'COMPILER_UNAVAILABLE' });
    }
    const built = okFront && (await buildBackend(ctx, { timings }));
    if (procTracker.cancelled) {
      setJob(job.jobId, markCancelled(job, timings, started));
      return job;
    }
    if (!built) {
      if (job.status === 'running') job.status = 'compile_error';
      job.stages.run = stageRecord(STAGE.skipped);
      job.durationMs = Date.now() - started;
      timings.totalMs = job.durationMs;
      setJob(job.jobId, job);
      return job;
    }

    job.stages.run = stageRecord(STAGE.running);
    const tRun = Date.now();
    const run = await ctx.ex.runProgram(EXE_NAME, { input: stdin, timeoutMs: config.runTimeoutMs });
    timings.runMs = Date.now() - tRun;
    normalizeNativeExit(run);
    job.runtimeExit = run.exitCode;
    job.execution = {
      exitCode: run.exitCode,
      signal: run.signal,
      timedOut: run.timedOut,
      cancelled: Boolean(run.cancelled),
      truncated: Boolean(run.truncated),
      durationMs: run.durationMs,
      nativeExitCode: run.nativeExitCode ?? run.exitCode,
      stdout: run.stdout || '',
      stderr: run.stderr || '',
      stdinBytes: Buffer.byteLength(stdin, 'utf8'),
      sandbox: ctx.ex.kind,
      limits: sandboxLimits(),
      outcome: run.timedOut
        ? 'timeout'
        : run.cancelled
          ? 'cancelled'
          : run.spawnError
            ? 'spawn_error'
            : run.signal && run.exitCode == null
              ? 'signaled'
              : 'finished',
    };

    if (run.timedOut) {
      job.stages.run = stageRecord(STAGE.failed, { error: 'TIMEOUT' });
      job.status = 'run_timeout';
    } else if (run.cancelled) {
      job.stages.run = stageRecord(STAGE.failed, { error: 'CANCELLED' });
      job.status = 'cancelled';
    } else if (run.spawnError) {
      job.stages.run = stageRecord(STAGE.failed, { error: run.error });
      job.status = 'run_error';
    } else if (run.signal && run.exitCode == null) {
      // Terminated by signal (e.g. SIGSEGV) — distinct from a non-zero program return.
      job.stages.run = stageRecord(STAGE.failed, { error: run.signal });
      job.status = 'run_error';
    } else {
      // Process finished; a non-zero exit is a valid program result, not a crash.
      job.stages.run = stageRecord(STAGE.passed);
      job.status = 'ok';
    }
    job.durationMs = Date.now() - started;
    timings.totalMs = job.durationMs;
    setJob(job.jobId, job);
    return job;
  });
}

const ARTIFACT_FILES = {
  llvm_ir: 'output.ll',
  assembly: 'output.s',
  object: 'output.o',
  executable: EXE_NAME,
};

export async function getArtifact(jobId, type) {
  const job = getJob(jobId);
  if (!job) {
    throw new AppError('Job not found or expired', { status: 404, code: 'JOB_NOT_FOUND' });
  }
  if (Date.now() - job.createdAt > config.artifactTtlMs) {
    throw new AppError('Artifact expired', { status: 410, code: 'ARTIFACT_EXPIRED' });
  }
  const file = type === 'source' ? SOURCE_NAME[job.lang || 'cminor'] : ARTIFACT_FILES[type];
  if (!file) {
    throw new AppError('Unknown artifact type', { status: 400, code: 'INVALID_ARTIFACT_TYPE' });
  }
  const dir = jobDir(jobId);
  const full = path.resolve(path.join(dir, file));
  if (!full.startsWith(path.resolve(dir))) {
    throw new AppError('Path traversal rejected', { status: 400, code: 'PATH_TRAVERSAL' });
  }
  try {
    const data = await fs.readFile(full);
    return { jobId, type, filename: file, data };
  } catch {
    throw new AppError('Artifact not available', { status: 404, code: 'ARTIFACT_MISSING' });
  }
}

export function publicJobView(job) {
  if (!job) return null;
  return {
    jobId: job.jobId,
    lang: job.lang || 'cminor',
    sandbox: job.sandbox || config.executor,
    sourceHash: job.sourceHash,
    status: job.status,
    compilerVersion: job.compilerVersion,
    backend: job.backend,
    target: job.target,
    durationMs: job.durationMs,
    compilerExit: job.compilerExit,
    runtimeExit: job.runtimeExit,
    timings: job.timings || emptyTimings(),
    stages: job.stages,
    tokens: job.tokens,
    ast: job.ast,
    symbols: job.symbols,
    studentIr: job.studentIr
      ? {
          text: job.studentIr.text,
          functions: job.studentIr.functions,
          instructions: job.studentIr.instructions,
        }
      : null,
    optimizedIr: job.optimizedIr || null,
    cfg: job.cfg,
    llvmIr: job.llvmIr,
    assembly: job.assembly,
    diagnostics: job.diagnostics,
    artifacts: job.artifacts,
    execution: job.execution || null,
    languageNotes: job.languageNotes || null,
    logs: {
      stderr: job.logs?.stderr || '',
    },
  };
}

export { createProcessTracker };
