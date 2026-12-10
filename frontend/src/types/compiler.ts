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

export interface CompileResult {
  jobId: string;
  sourceHash: string;
  status: string;
  compilerVersion: string | null;
  backend: string;
  target: string;
  durationMs: number;
  compilerExit: number | null;
  runtimeExit: number | null;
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
  cfg: Array<{
    function: string;
    blocks: Array<{ id: string; label: string; instructions: Array<{ index: number; text: string; opcode: string | null }> }>;
    edges: Array<{ from: string; to: string; kind: string; fromLabel: string; toLabel: string }>;
  }>;
  llvmIr: string | null;
  assembly: string | null;
  diagnostics: Diagnostic[];
  artifacts: Array<{ type: string; name: string; size: number; available: boolean }>;
  execution: {
    exitCode: number | null;
    signal: string | null;
    timedOut: boolean;
    durationMs: number;
    stdout: string;
    stderr: string;
  } | null;
}

export interface ApiEnvelope<T> {
  ok: boolean;
  result?: T;
  error?: { code: string; message: string };
  [key: string]: unknown;
}
