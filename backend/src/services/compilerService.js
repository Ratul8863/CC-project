import fs from 'node:fs/promises';
import path from 'node:path';
import { v4 as uuidv4 } from 'uuid';
import { config } from '../config/index.js';
import { runCminorcc, runGcc, runProcess } from '../compiler/processAdapter.js';
import { createProcessTracker } from '../compiler/processTracker.js';
import { parseDiagnostics } from '../compiler/parsers/diagnostics.js';
import { parseTokens } from '../compiler/parsers/tokens.js';
import { parseAst } from '../compiler/parsers/ast.js';
import { parseSymbols } from '../compiler/parsers/symbols.js';
import { parseStudentIr } from '../compiler/parsers/ir.js';
import { ensureJobsRoot, jobDir, setJob, getJob } from './jobStore.js';
import { sha256 } from '../utils/hash.js';
import { AppError } from '../utils/errors.js';

const IS_WINDOWS = process.platform === 'win32';
const EXE_NAME = IS_WINDOWS ? 'program.exe' : 'program';
const TARGET_TRIPLE = IS_WINDOWS ? 'x86_64-w64-windows-gnu' : 'x86_64-pc-linux-gnu';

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

function validateSource(source) {
  if (typeof source !== 'string') {
    throw new AppError('source must be a string', { status: 400, code: 'INVALID_REQUEST' });
  }
  const bytes = Buffer.byteLength(source, 'utf8');
  if (bytes === 0) {
    throw new AppError('source must not be empty', { status: 400, code: 'EMPTY_SOURCE' });
  }
  if (bytes > config.maxSourceBytes) {
    throw new AppError(`source exceeds max size of ${config.maxSourceBytes} bytes`, {
      status: 413,
      code: 'SOURCE_TOO_LARGE',
      details: { bytes, max: config.maxSourceBytes },
    });
  }
  return bytes;
}

async function writeJobSource(dir, source) {
  await fs.mkdir(dir, { recursive: true });
  const srcPath = path.join(dir, 'input.cm');
  await fs.writeFile(srcPath, source, 'utf8');
  return srcPath;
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

export async function getToolchainHealth() {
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
    allowNativeRun: config.allowNativeRun,
    activeJobs,
    queueDepth: waitQueue.length,
    toolchain: checks,
  };
}

export async function getCapabilities() {
  const r = await runCminorcc(['--capabilities'], { timeoutMs: 5000 });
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
  return { ok: r.exitCode === 0, exitCode: r.exitCode, text, fields: map, raw: text };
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

export async function listExamples() {
  const items = [];
  for (const ex of EXAMPLE_META) {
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
  const meta = EXAMPLE_META.find((e) => e.id === id);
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

async function dumpStage(srcPath, flag, cwd, tracker) {
  return runCminorcc([flag, srcPath], {
    cwd,
    timeoutMs: config.compileTimeoutMs,
    tracker,
  });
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

function baseJob(source) {
  const jobId = uuidv4();
  return {
    jobId,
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
    cfg: [],
    llvmIr: null,
    assembly: null,
    diagnostics: [],
    artifacts: [],
    logs: { stdout: '', stderr: '' },
    execution: null,
    languageNotes: {
      stdoutSupported: false,
      stdinSupported: false,
      ioNote:
        'C Minor has no printf/scanf or other I/O builtins. Programs communicate results via the process exit code from main.',
    },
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

export async function checkSource(source) {
  validateSource(source);
  return withConcurrency(async () => {
    await ensureJobsRoot();
    const job = baseJob(source);
    const dir = jobDir(job.jobId);
    const srcPath = await writeJobSource(dir, source);
    const started = Date.now();
    const r = await runCminorcc(['--check', srcPath], {
      cwd: dir,
      timeoutMs: config.compileTimeoutMs,
    });
    job.durationMs = Date.now() - started;
    job.compilerExit = r.exitCode;
    job.diagnostics = parseDiagnostics(r.stderr);
    job.logs = { stdout: r.stdout, stderr: r.stderr };
    if (r.spawnError) {
      job.status = 'infrastructure_error';
      job.stages.lexical = stageRecord(STAGE.failed, { error: r.error });
      setJob(job.jobId, job);
      throw new AppError('Compiler process failed to start', {
        status: 503,
        code: 'COMPILER_UNAVAILABLE',
        details: { jobId: job.jobId, error: r.error },
      });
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
      failFromDiagnostics(job);
    }
    setJob(job.jobId, job);
    return job;
  });
}

function failFromDiagnostics(job) {
  const cats = new Set(job.diagnostics.map((d) => d.category));
  if ([...cats].some((c) => /LEXICAL|UNSUPPORTED_PREPROCESSING|UNSUPPORTED_LINE/.test(c))) {
    job.stages.lexical = stageRecord(STAGE.failed);
    job.stages.syntax = stageRecord(STAGE.skipped);
    job.stages.semantic = stageRecord(STAGE.skipped);
  } else if ([...cats].some((c) => /SYNTAX/.test(c))) {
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

export async function analyzeSource(source) {
  validateSource(source);
  return withConcurrency(async () => {
    await ensureJobsRoot();
    const job = baseJob(source);
    const dir = jobDir(job.jobId);
    const srcPath = await writeJobSource(dir, source);
    const started = Date.now();

    const check = await runCminorcc(['--check', srcPath], { cwd: dir });
    job.diagnostics = parseDiagnostics(check.stderr);
    job.compilerExit = check.exitCode;
    job.logs.stderr += check.stderr || '';

    if (check.spawnError) {
      job.status = 'infrastructure_error';
      setJob(job.jobId, job);
      throw new AppError('Compiler process failed to start', {
        status: 503,
        code: 'COMPILER_UNAVAILABLE',
        details: { jobId: job.jobId },
      });
    }

    // Tokens even on some failures may still dump; try always.
    job.stages.lexical = stageRecord(STAGE.running);
    const tok = await dumpStage(srcPath, '--dump-tokens', dir);
    if (tok.exitCode === 0) {
      job.tokens = parseTokens(tok.stdout);
      job.stages.lexical = stageRecord(STAGE.passed, { tokenCount: job.tokens.length });
    } else {
      job.diagnostics.push(...parseDiagnostics(tok.stderr));
      job.stages.lexical = stageRecord(STAGE.failed);
    }

    if (check.exitCode !== 0) {
      failFromDiagnostics(job);
      if (job.stages.lexical.status === STAGE.passed && job.stages.syntax.status === STAGE.failed) {
        /* keep */
      }
      job.status = 'compile_error';
      job.durationMs = Date.now() - started;
      setJob(job.jobId, job);
      return job;
    }

    job.stages.syntax = stageRecord(STAGE.running);
    const astDump = await dumpStage(srcPath, '--dump-ast', dir);
    if (astDump.exitCode === 0) {
      job.ast = parseAst(astDump.stdout);
      job.stages.syntax = stageRecord(STAGE.passed);
    } else {
      job.stages.syntax = stageRecord(STAGE.failed);
      job.diagnostics.push(...parseDiagnostics(astDump.stderr));
    }

    job.stages.semantic = stageRecord(STAGE.running);
    const symDump = await dumpStage(srcPath, '--dump-symbols', dir);
    if (symDump.exitCode === 0) {
      job.symbols = parseSymbols(symDump.stdout);
      job.stages.semantic = stageRecord(STAGE.passed);
    } else {
      job.stages.semantic = stageRecord(STAGE.failed);
      job.diagnostics.push(...parseDiagnostics(symDump.stderr));
    }

    job.stages.student_ir = stageRecord(STAGE.running);
    const irDump = await dumpStage(srcPath, '--dump-ir', dir);
    if (irDump.exitCode === 0) {
      const parsed = parseStudentIr(irDump.stdout);
      job.studentIr = parsed;
      job.cfg = parsed.cfg;
      job.stages.student_ir = stageRecord(STAGE.passed);
    } else {
      job.stages.student_ir = stageRecord(STAGE.failed);
      job.diagnostics.push(...parseDiagnostics(irDump.stderr));
    }

    job.stages.llvm_ir = stageRecord(STAGE.skipped);
    job.stages.assembly = stageRecord(STAGE.skipped);
    job.stages.object = stageRecord(STAGE.skipped);
    job.stages.executable = stageRecord(STAGE.skipped);

    job.status = 'ok';
    job.durationMs = Date.now() - started;
    setJob(job.jobId, job);
    return job;
  });
}

export async function compileSource(source, { emitExecutable = true } = {}) {
  validateSource(source);
  return withConcurrency(async () => {
    await ensureJobsRoot();
    const job = baseJob(source);
    const dir = jobDir(job.jobId);
    const srcPath = await writeJobSource(dir, source);
    const started = Date.now();

    const analyzed = await analyzeSourceInner(job, srcPath, dir);
    if (analyzed !== true) {
      job.durationMs = Date.now() - started;
      setJob(job.jobId, job);
      return job;
    }

    const llPath = path.join(dir, 'output.ll');
    const sPath = path.join(dir, 'output.s');
    const oPath = path.join(dir, 'output.o');
    const exePath = path.join(dir, EXE_NAME);

    job.stages.llvm_ir = stageRecord(STAGE.running);
    const ll = await runCminorcc(['--emit-backend-ir', srcPath, '-o', llPath], { cwd: dir });
    if (ll.exitCode !== 0 || ll.spawnError) {
      job.stages.llvm_ir = stageRecord(STAGE.failed);
      job.diagnostics.push(...parseDiagnostics(ll.stderr));
      skipBackend(job, 'llvm_ir');
      job.status = ll.spawnError ? 'infrastructure_error' : 'compile_error';
      job.compilerExit = ll.exitCode;
      job.durationMs = Date.now() - started;
      setJob(job.jobId, job);
      return job;
    }
    job.llvmIr = await readTextIfExists(llPath);
    job.stages.llvm_ir = stageRecord(STAGE.passed);
    job.artifacts.push(await fileMeta(llPath, 'llvm_ir'));

    job.stages.assembly = stageRecord(STAGE.running);
    const asm = await runCminorcc([srcPath, '-o', sPath], { cwd: dir });
    job.compilerExit = asm.exitCode;
    job.logs.stderr += asm.stderr || '';
    if (asm.exitCode !== 0 || asm.spawnError) {
      job.stages.assembly = stageRecord(STAGE.failed);
      job.diagnostics.push(...parseDiagnostics(asm.stderr));
      // preserve .s if any
      job.assembly = await readTextIfExists(sPath);
      if (job.assembly) job.artifacts.push(await fileMeta(sPath, 'assembly'));
      skipBackend(job, 'assembly');
      job.status = asm.spawnError ? 'infrastructure_error' : 'compile_error';
      job.durationMs = Date.now() - started;
      setJob(job.jobId, job);
      return job;
    }
    job.assembly = await readTextIfExists(sPath);
    job.stages.assembly = stageRecord(STAGE.passed);
    job.artifacts.push(await fileMeta(sPath, 'assembly'));

    if (!emitExecutable) {
      job.status = 'ok';
      job.durationMs = Date.now() - started;
      setJob(job.jobId, job);
      return job;
    }

    job.stages.object = stageRecord(STAGE.running);
    const obj = await runGcc(['-c', sPath, '-o', oPath], { cwd: dir });
    if (obj.exitCode !== 0 || obj.spawnError) {
      job.stages.object = stageRecord(STAGE.failed, { error: obj.stderr || obj.error });
      job.stages.executable = stageRecord(STAGE.skipped);
      job.status = 'link_error';
      job.durationMs = Date.now() - started;
      setJob(job.jobId, job);
      return job;
    }
    job.stages.object = stageRecord(STAGE.passed);
    job.artifacts.push(await fileMeta(oPath, 'object'));

    job.stages.executable = stageRecord(STAGE.running);
    const link = await runGcc(['-no-pie', oPath, '-o', exePath], { cwd: dir });
    if (link.exitCode !== 0 || link.spawnError) {
      job.stages.executable = stageRecord(STAGE.failed, { error: link.stderr || link.error });
      job.status = 'link_error';
      job.durationMs = Date.now() - started;
      setJob(job.jobId, job);
      return job;
    }
    job.stages.executable = stageRecord(STAGE.passed);
    job.artifacts.push(await fileMeta(exePath, 'executable'));
    job.status = 'ok';
    job.durationMs = Date.now() - started;
    setJob(job.jobId, job);
    return job;
  });
}

async function analyzeSourceInner(job, srcPath, dir, tracker) {
  const check = await runCminorcc(['--check', srcPath], { cwd: dir, tracker });
  job.diagnostics = parseDiagnostics(check.stderr);
  job.compilerExit = check.exitCode;
  job.logs.stderr += check.stderr || '';
  if (tracker?.cancelled) return false;
  if (check.spawnError) {
    job.status = 'infrastructure_error';
    return false;
  }

  const tok = await dumpStage(srcPath, '--dump-tokens', dir, tracker);
  if (tracker?.cancelled) return false;
  if (tok.exitCode === 0) {
    job.tokens = parseTokens(tok.stdout);
    job.stages.lexical = stageRecord(STAGE.passed, { tokenCount: job.tokens.length });
  } else {
    job.stages.lexical = stageRecord(STAGE.failed);
    job.diagnostics.push(...parseDiagnostics(tok.stderr));
  }

  if (check.exitCode !== 0) {
    failFromDiagnostics(job);
    job.status = 'compile_error';
    return false;
  }

  const astDump = await dumpStage(srcPath, '--dump-ast', dir, tracker);
  if (tracker?.cancelled) return false;
  job.ast = astDump.exitCode === 0 ? parseAst(astDump.stdout) : null;
  job.stages.syntax = stageRecord(astDump.exitCode === 0 ? STAGE.passed : STAGE.failed);

  const symDump = await dumpStage(srcPath, '--dump-symbols', dir, tracker);
  if (tracker?.cancelled) return false;
  job.symbols = symDump.exitCode === 0 ? parseSymbols(symDump.stdout) : [];
  job.stages.semantic = stageRecord(symDump.exitCode === 0 ? STAGE.passed : STAGE.failed);

  const irDump = await dumpStage(srcPath, '--dump-ir', dir, tracker);
  if (tracker?.cancelled) return false;
  if (irDump.exitCode === 0) {
    const parsed = parseStudentIr(irDump.stdout);
    job.studentIr = parsed;
    job.cfg = parsed.cfg;
    job.stages.student_ir = stageRecord(STAGE.passed);
  } else {
    job.stages.student_ir = stageRecord(STAGE.failed);
    return false;
  }
  return true;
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

export async function runSource(source, { tracker } = {}) {
  if (!config.allowNativeRun) {
    throw new AppError('Native execution is disabled', { status: 403, code: 'RUN_DISABLED' });
  }
  validateSource(source);
  const procTracker = tracker || createProcessTracker();

  return withConcurrency(async () => {
    await ensureJobsRoot();
    const job = baseJob(source);
    const dir = jobDir(job.jobId);
    const srcPath = await writeJobSource(dir, source);
    const started = Date.now();
    const timings = job.timings;
    setJob(job.jobId, job);

    const tFront = Date.now();
    const okFront = await analyzeSourceInner(job, srcPath, dir, procTracker);
    timings.frontendMs = Date.now() - tFront;
    if (procTracker.cancelled) {
      setJob(job.jobId, markCancelled(job, timings, started));
      return job;
    }
    if (!okFront) {
      job.durationMs = Date.now() - started;
      timings.totalMs = job.durationMs;
      setJob(job.jobId, job);
      return job;
    }

    const llPath = path.join(dir, 'output.ll');
    const sPath = path.join(dir, 'output.s');
    const oPath = path.join(dir, 'output.o');
    const exePath = path.join(dir, EXE_NAME);

    job.stages.llvm_ir = stageRecord(STAGE.running);
    const tLl = Date.now();
    const ll = await runCminorcc(['--emit-backend-ir', srcPath, '-o', llPath], {
      cwd: dir,
      tracker: procTracker,
    });
    timings.llvmMs = Date.now() - tLl;
    if (procTracker.cancelled) {
      setJob(job.jobId, markCancelled(job, timings, started));
      return job;
    }
    if (ll.exitCode !== 0 || ll.spawnError) {
      job.stages.llvm_ir = stageRecord(STAGE.failed);
      job.diagnostics.push(...parseDiagnostics(ll.stderr));
      skipBackend(job, 'llvm_ir');
      job.status = ll.spawnError ? 'infrastructure_error' : 'compile_error';
      job.compilerExit = ll.exitCode;
      job.durationMs = Date.now() - started;
      timings.totalMs = job.durationMs;
      setJob(job.jobId, job);
      return job;
    }
    job.llvmIr = await readTextIfExists(llPath);
    job.stages.llvm_ir = stageRecord(STAGE.passed);
    job.artifacts.push(await fileMeta(llPath, 'llvm_ir'));

    job.stages.assembly = stageRecord(STAGE.running);
    const tAsm = Date.now();
    const asm = await runCminorcc([srcPath, '-o', sPath], { cwd: dir, tracker: procTracker });
    timings.assemblyMs = Date.now() - tAsm;
    job.compilerExit = asm.exitCode;
    if (procTracker.cancelled) {
      setJob(job.jobId, markCancelled(job, timings, started));
      return job;
    }
    if (asm.exitCode !== 0 || asm.spawnError) {
      job.stages.assembly = stageRecord(STAGE.failed);
      job.diagnostics.push(...parseDiagnostics(asm.stderr));
      job.assembly = await readTextIfExists(sPath);
      skipBackend(job, 'assembly');
      job.status = asm.spawnError ? 'infrastructure_error' : 'compile_error';
      job.durationMs = Date.now() - started;
      timings.totalMs = job.durationMs;
      setJob(job.jobId, job);
      return job;
    }
    job.assembly = await readTextIfExists(sPath);
    job.stages.assembly = stageRecord(STAGE.passed);
    job.artifacts.push(await fileMeta(sPath, 'assembly'));

    job.stages.object = stageRecord(STAGE.running);
    const tObj = Date.now();
    const obj = await runGcc(['-c', sPath, '-o', oPath], { cwd: dir, tracker: procTracker });
    timings.objectMs = Date.now() - tObj;
    if (procTracker.cancelled) {
      setJob(job.jobId, markCancelled(job, timings, started));
      return job;
    }
    if (obj.exitCode !== 0 || obj.spawnError) {
      job.stages.object = stageRecord(STAGE.failed, { error: obj.stderr || obj.error });
      job.stages.executable = stageRecord(STAGE.skipped);
      job.stages.run = stageRecord(STAGE.skipped);
      job.status = 'link_error';
      job.durationMs = Date.now() - started;
      timings.totalMs = job.durationMs;
      setJob(job.jobId, job);
      return job;
    }
    job.stages.object = stageRecord(STAGE.passed);
    job.artifacts.push(await fileMeta(oPath, 'object'));

    job.stages.executable = stageRecord(STAGE.running);
    const tLink = Date.now();
    const link = await runGcc(['-no-pie', oPath, '-o', exePath], { cwd: dir, tracker: procTracker });
    timings.linkMs = Date.now() - tLink;
    if (procTracker.cancelled) {
      setJob(job.jobId, markCancelled(job, timings, started));
      return job;
    }
    if (link.exitCode !== 0 || link.spawnError) {
      job.stages.executable = stageRecord(STAGE.failed, { error: link.stderr || link.error });
      job.stages.run = stageRecord(STAGE.skipped);
      job.status = 'link_error';
      job.durationMs = Date.now() - started;
      timings.totalMs = job.durationMs;
      setJob(job.jobId, job);
      return job;
    }
    job.stages.executable = stageRecord(STAGE.passed);
    job.artifacts.push(await fileMeta(exePath, 'executable'));

    job.stages.run = stageRecord(STAGE.running);
    const tRun = Date.now();
    const run = await runProcess(exePath, [], {
      cwd: dir,
      timeoutMs: config.runTimeoutMs,
      tracker: procTracker,
    });
    timings.runMs = Date.now() - tRun;
    job.runtimeExit = run.exitCode;
    job.execution = {
      exitCode: run.exitCode,
      signal: run.signal,
      timedOut: run.timedOut,
      cancelled: Boolean(run.cancelled),
      truncated: Boolean(run.truncated),
      durationMs: run.durationMs,
      stdout: run.stdout || '',
      stderr: run.stderr || '',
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
      // Process finished; non-zero exit is a valid C Minor program result, not a crash.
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
  source: 'input.cm',
};

export async function getArtifact(jobId, type) {
  const job = getJob(jobId);
  if (!job) {
    throw new AppError('Job not found or expired', { status: 404, code: 'JOB_NOT_FOUND' });
  }
  if (Date.now() - job.createdAt > config.artifactTtlMs) {
    throw new AppError('Artifact expired', { status: 410, code: 'ARTIFACT_EXPIRED' });
  }
  const file = ARTIFACT_FILES[type];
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
