import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const __dirname = path.dirname(fileURLToPath(import.meta.url));
const BACKEND_ROOT = path.resolve(__dirname, '../..');
const DEFAULT_PROJECT_ROOT = path.resolve(BACKEND_ROOT, '..');

function intEnv(name, fallback) {
  const v = process.env[name];
  if (v === undefined || v === '') return fallback;
  const n = Number.parseInt(v, 10);
  return Number.isFinite(n) ? n : fallback;
}

function boolEnv(name, fallback) {
  const v = process.env[name];
  if (v === undefined || v === '') return fallback;
  return ['1', 'true', 'yes', 'on'].includes(String(v).toLowerCase());
}

// Native Windows: use the MSYS2 UCRT64 toolchain (llc + clang) when installed.
const IS_WINDOWS = process.platform === 'win32';
const MSYS2_UCRT64_BIN = process.env.MSYS2_BIN || 'C:\\msys64\\ucrt64\\bin';
if (IS_WINDOWS && fs.existsSync(MSYS2_UCRT64_BIN)) {
  const parts = (process.env.PATH || '').split(path.delimiter);
  if (!parts.some((p) => p.toLowerCase() === MSYS2_UCRT64_BIN.toLowerCase())) {
    process.env.PATH = [MSYS2_UCRT64_BIN, ...parts].join(path.delimiter);
  }
}

const corsOrigin = (process.env.CORS_ORIGIN || 'http://127.0.0.1:5173,http://localhost:5173')
  .split(',')
  .map((s) => s.trim())
  .filter(Boolean);

export const config = {
  host: process.env.HOST || '127.0.0.1',
  port: intEnv('PORT', 3001),
  nodeEnv: process.env.NODE_ENV || 'development',
  projectRoot: process.env.PROJECT_ROOT || DEFAULT_PROJECT_ROOT,
  cminorccPath: process.env.CMINORCC_PATH || path.join(DEFAULT_PROJECT_ROOT, 'cminorcc'),
  llcPath: process.env.LLC_PATH || 'llc',
  // GNU as cannot assemble newer LLVM's Windows SEH directives; clang's assembler can.
  gccPath: process.env.GCC_PATH || (IS_WINDOWS ? 'clang' : 'gcc'),
  examplesDir: process.env.EXAMPLES_DIR || path.join(DEFAULT_PROJECT_ROOT, 'examples'),
  verificationDir:
    process.env.VERIFICATION_DIR || path.join(DEFAULT_PROJECT_ROOT, 'outputs', 'verification'),
  jobsDir: process.env.JOBS_DIR || path.join(BACKEND_ROOT, '.jobs'),
  maxSourceBytes: intEnv('MAX_SOURCE_BYTES', 32768),
  compileTimeoutMs: intEnv('COMPILE_TIMEOUT_MS', 15000),
  runTimeoutMs: intEnv('RUN_TIMEOUT_MS', 5000),
  maxConcurrentJobs: intEnv('MAX_CONCURRENT_JOBS', 4),
  maxQueue: intEnv('MAX_QUEUE', 16),
  maxOutputBytes: intEnv('MAX_OUTPUT_BYTES', 1024 * 1024),
  jobRetentionMs: intEnv('JOB_RETENTION_MS', 5 * 60 * 1000),
  artifactTtlMs: intEnv('ARTIFACT_TTL_MS', 5 * 60 * 1000),
  rateLimitWindowMs: intEnv('RATE_LIMIT_WINDOW_MS', 60_000),
  rateLimitMax: intEnv('RATE_LIMIT_MAX', 120),
  corsOrigin,
  allowNativeRun: boolEnv('ALLOW_NATIVE_RUN', true),
  trustedLocalOnly: boolEnv('TRUSTED_LOCAL_ONLY', true),
};

export default config;
