export type StageStatus = 'pending' | 'running' | 'passed' | 'failed' | 'skipped';

export interface StageInfo {
  status: StageStatus;
  [key: string]: unknown;
}

export interface Diagnostic {
  severity: string;
  category: string;
  path: string | null;
  line: number | null;
  column: number | null;
  message: string;
  raw?: string;
}

export interface TokenRow {
  index: number;
  line: number | null;
  column: number | null;
  kind: string;
  lexeme: string;
  int_value?: number;
}

export interface AstNode {
  id: string;
  label: string;
  category: string;
  span: { line: number; column: number } | null;
  depth: number;
}

export type ExecutionOutcome =
  | 'finished'
  | 'timeout'
  | 'cancelled'
  | 'spawn_error'
  | 'signaled';

export interface ExecutionInfo {
  exitCode: number | null;
  signal: string | null;
  timedOut: boolean;
  cancelled?: boolean;
  truncated?: boolean;
  durationMs: number;
  stdout: string;
  stderr: string;
  outcome?: ExecutionOutcome;
  /** Raw platform exit code before normalisation (e.g. Windows NTSTATUS). */
  nativeExitCode?: number | null;
  /** Where the program ran: an isolated Docker container or the local host. */
  sandbox?: 'docker' | 'local';
  limits?: { timeoutMs?: number; memoryMb?: number; pids?: number; cpus?: number };
}

export interface PipelineTimings {
  frontendMs: number | null;
  llvmMs: number | null;
  assemblyMs: number | null;
  objectMs: number | null;
  linkMs: number | null;
  runMs: number | null;
  totalMs: number;
}

export interface LanguageNotes {
  stdoutSupported: boolean;
  stdinSupported: boolean;
  ioNote: string;
}

export interface OptStats {
  passes: Array<{ name: string; count: number }>;
  instructionsBefore: number | null;
  instructionsAfter: number | null;
  iterations: number | null;
}

export type OptimizedIr =
  | {
      text: string;
      functions: Array<{ name: string; returnType: string; params: string; locals: string[]; text: string }>;
      instructions: Array<Record<string, unknown>>;
      stats: OptStats;
    }
  | { error: string };

export interface CompileResult {
  jobId: string;
  sourceHash: string;
  /** Language mode echoed by the backend ('cminor' | 'c17'); absent on older backends. */
  lang?: 'cminor' | 'c17';
  status: string;
  compilerVersion: string | null;
  backend: string;
  target: string;
  durationMs: number;
  compilerExit: number | null;
  runtimeExit: number | null;
  timings?: PipelineTimings;
  stages: Record<string, StageInfo>;
  tokens: TokenRow[];
  ast: {
    rootId: string | null;
    nodes: AstNode[];
    edges: { parent: string; child: string }[];
    text: string;
  } | null;
  symbols: Array<{
    id: string;
    kind: string;
    type: string | null;
    name: string | null;
    signature: string | null;
    scope: number | null;
    defined: boolean | null;
    line: number | null;
    column: number | null;
  }>;
  studentIr: {
    text: string;
    functions: Array<{ name: string; returnType: string; params: string; locals: string[]; text: string }>;
    instructions: Array<Record<string, unknown>>;
  } | null;
  /** Extended C only: `cminorcc --dump-opt-ir` (absent/null for C Minor). */
  optimizedIr?: OptimizedIr | null;
  cfg: Array<{
    function: string;
    blocks: Array<{ id: string; label: string; instructions: Array<{ index: number; text: string; opcode: string | null }> }>;
    edges: Array<{ from: string; to: string; kind: string; fromLabel: string; toLabel: string }>;
  }>;
  llvmIr: string | null;
  assembly: string | null;
  diagnostics: Diagnostic[];
  artifacts: Array<{ type: string; name: string; size: number; available: boolean }>;
  execution: ExecutionInfo | null;
  languageNotes?: LanguageNotes | null;
  logs?: { stderr?: string };
}

export interface ApiEnvelope<T> {
  ok: boolean;
  result?: T;
  cancelled?: boolean;
  requestCompleted?: boolean;
  error?: { code: string; message: string };
  [key: string]: unknown;
}
