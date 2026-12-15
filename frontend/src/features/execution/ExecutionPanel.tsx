import { useEffect, useMemo, useState } from 'react';
import { CheckCircle2, ClipboardCopy, Eraser, Timer, AlertTriangle, ShieldCheck, Keyboard } from 'lucide-react';
import type { CompileResult } from '../../types/compiler';
import type { LangMode } from '../../utils/language';

const CMINOR_IO_NOTE =
  'C Minor has no printf/scanf or other I/O builtins. Programs communicate results via the process exit code from main.';
const C17_IO_NOTE =
  'Extended C mode links the real C library: printf/puts/putchar write to stdout, scanf/getchar read the Input (stdin) panel.';

export const STDIN_MAX_BYTES = 64 * 1024;

type ConsoleState =
  | 'ready'
  | 'pipeline_busy'
  | 'completed'
  | 'empty_stdout'
  | 'compile_failed'
  | 'runtime_failed'
  | 'timeout'
  | 'cancelled'
  | 'network_error'
  | 'stale';

function fmtMs(v: number | null | undefined): string {
  if (v == null || Number.isNaN(v)) return '—';
  if (v < 1000) return `${Math.round(v)} ms`;
  return `${(v / 1000).toFixed(2)} s`;
}

function compilationStatus(result: CompileResult | null, busy: boolean): string {
  if (busy) return 'Compiling…';
  if (!result) return 'Not compiled';
  if (result.status === 'compile_error' || result.status === 'link_error') return 'Failed';
  if (result.status === 'infrastructure_error') return 'Toolchain error';
  if (result.status === 'cancelled') return 'Cancelled';
  if (['object', 'executable'].some((k) => result.stages[k]?.status === 'passed')) return 'Succeeded';
  if (result.stages.assembly?.status === 'passed') return 'Assembly ready';
  return result.status;
}

function runtimeStatusLabel(
  result: CompileResult | null,
  busy: boolean,
  networkError: string | null,
  clientCancelled: boolean,
): string {
  if (networkError) return 'Backend / network failure';
  if (clientCancelled) return 'Cancelled';
  if (busy) return 'In progress…';
  if (!result) return 'Not executed';
  const ex = result.execution;
  if (result.status === 'compile_error' || result.status === 'link_error') return 'Skipped (compile failed)';
  if (result.status === 'run_timeout' || ex?.timedOut) return 'Timed out';
  if (result.status === 'cancelled' || ex?.cancelled) return 'Cancelled';
  if (result.status === 'run_error' || ex?.outcome === 'signaled' || ex?.outcome === 'spawn_error') {
    return ex?.signal ? `Terminated (${ex.signal})` : 'Runtime failure';
  }
  if (ex?.outcome === 'finished' || result.stages.run?.status === 'passed') {
    const code = ex?.exitCode ?? result.runtimeExit;
    if (code === 0) return 'Completed (exit 0)';
    if (code != null) return `Completed (exit ${code})`;
    return 'Completed';
  }
  if (result.stages.run?.status === 'skipped') return 'Not run';
  return result.status;
}

function resolveConsoleState(opts: {
  result: CompileResult | null;
  busy: 'check' | 'analyze' | 'compile' | 'run' | null;
  networkError: string | null;
  isStale: boolean;
  clientCancelled: boolean;
}): ConsoleState {
  const { result, busy, networkError, isStale, clientCancelled } = opts;
  if (networkError) return 'network_error';
  if (clientCancelled) return 'cancelled';
  if (isStale && result) return 'stale';
  // No streaming stage events from the API — show one honest in-progress state.
  if (busy === 'run' || busy === 'compile') return 'pipeline_busy';
  if (!result) return 'ready';
  if (result.status === 'compile_error' || result.status === 'link_error') return 'compile_failed';
  if (result.status === 'run_timeout' || result.execution?.timedOut) return 'timeout';
  if (result.status === 'cancelled' || result.execution?.cancelled) return 'cancelled';
  if (result.status === 'run_error' || result.execution?.outcome === 'signaled') return 'runtime_failed';
  if (result.execution || result.stages.run?.status === 'passed') {
    const out = result.execution?.stdout ?? '';
    return out.length === 0 ? 'empty_stdout' : 'completed';
  }
  return 'ready';
}

function StatusCard({ label, value, tone }: { label: string; value: string; tone?: 'ok' | 'err' | 'warn' | 'muted' }) {
  const color =
    tone === 'ok'
      ? 'text-[color:var(--ok)]'
      : tone === 'err'
        ? 'text-[color:var(--err)]'
        : tone === 'warn'
          ? 'text-[color:var(--warn)]'
          : 'text-ink';
  return (
    <div className="rounded-xl border border-line bg-surface p-3 shadow-panel">
      <div className="text-[10px] uppercase tracking-[0.12em] text-muted font-semibold">{label}</div>
      <div className={`font-mono text-sm mt-1.5 break-all ${color}`}>{value}</div>
    </div>
  );
}

export function ExecutionPanel({
  result,
  busy,
  networkError,
  isStale,
  clientCancelled = false,
  runTimeoutMs: runTimeoutDefault,
  lang = 'cminor',
  stdin = '',
  onStdinChange,
}: {
  result: CompileResult | null;
  busy: 'check' | 'analyze' | 'compile' | 'run' | null;
  networkError: string | null;
  isStale: boolean;
  clientCancelled?: boolean;
  runTimeoutMs?: number;
  lang?: LangMode;
  stdin?: string;
  onStdinChange?: (v: string) => void;
}) {
  const [cleared, setCleared] = useState(false);
  const [copied, setCopied] = useState(false);

  useEffect(() => {
    setCleared(false);
  }, [result?.jobId]);

  const consoleState = resolveConsoleState({ result, busy, networkError, isStale, clientCancelled });
  const timings = result?.timings;
  const ex = result?.execution;
  const notes = result?.languageNotes;
  const runTimeoutMs = ex?.limits?.timeoutMs ?? runTimeoutDefault;
  const resultLang: LangMode = result?.lang ?? lang;
  const stdinBytes = new TextEncoder().encode(stdin).length;
  const stdinTooLarge = stdinBytes > STDIN_MAX_BYTES;

  const banner = useMemo(() => {
    switch (consoleState) {
      case 'ready':
        return { text: 'Ready to execute. Press Run to compile and execute the program.', tone: 'muted' as const };
      case 'pipeline_busy':
        return {
          text:
            busy === 'compile'
              ? 'Compiling source code…'
              : 'Compile and execute pipeline in progress…',
          tone: 'warn' as const,
        };
      case 'compile_failed':
        return { text: 'Compilation failed — see diagnostics below. Execution was not started.', tone: 'err' as const };
      case 'runtime_failed':
        return {
          text: ex?.signal
            ? `Runtime terminated by signal ${ex.signal}.`
            : 'Runtime execution failed.',
          tone: 'err' as const,
        };
      case 'timeout':
        return {
          text: `Execution timed out${runTimeoutMs ? ` after ${fmtMs(runTimeoutMs)}` : ''}.`,
          tone: 'err' as const,
        };
      case 'cancelled':
        return { text: 'Execution cancelled.', tone: 'warn' as const };
      case 'network_error':
        return { text: networkError || 'Backend or network failure.', tone: 'err' as const };
      case 'stale':
        return { text: 'Source changed since last execution — results may be stale.', tone: 'warn' as const };
      case 'empty_stdout':
        return {
          text:
            'The program completed without producing standard output. Check the program exit code for its return status.',
          tone: 'ok' as const,
        };
      case 'completed':
        return { text: 'Execution completed.', tone: 'ok' as const };
      default:
        return { text: '', tone: 'muted' as const };
    }
  }, [consoleState, ex?.signal, networkError, runTimeoutMs, busy]);

  const stdoutText = cleared ? '' : ex?.stdout || '';
  const stderrText = cleared ? '' : ex?.stderr || '';
  const showConsole = Boolean(result || busy || networkError);

  const copyOutput = async () => {
    const parts = [
      `status=${result?.status ?? '—'}`,
      `compilerExit=${result?.compilerExit ?? '—'}`,
      `programExit=${ex?.exitCode ?? result?.runtimeExit ?? '—'}`,
      `signal=${ex?.signal ?? '—'}`,
      '',
      '--- stdout ---',
      stdoutText || '(empty)',
      '',
      '--- stderr ---',
      stderrText || '(empty)',
    ];
    await navigator.clipboard.writeText(parts.join('\n'));
    setCopied(true);
    setTimeout(() => setCopied(false), 1500);
  };

  const compileTone =
    compilationStatus(result, !!busy) === 'Succeeded'
      ? 'ok'
      : compilationStatus(result, !!busy).includes('Fail') || compilationStatus(result, !!busy).includes('error')
        ? 'err'
        : 'muted';

  const runtimeLabel = runtimeStatusLabel(result, !!busy, networkError, clientCancelled);
  const runtimeTone =
    runtimeLabel.includes('Completed')
      ? 'ok'
      : runtimeLabel.includes('Fail') ||
          runtimeLabel.includes('Timed') ||
          runtimeLabel.includes('Terminated') ||
          runtimeLabel.includes('network')
        ? 'err'
        : runtimeLabel.includes('Cancel') || runtimeLabel.includes('Skipped')
          ? 'warn'
          : 'muted';

  return (
    <div className="h-full overflow-auto p-4 sm:p-5 space-y-4">
      <div className="flex items-start justify-between gap-3 flex-wrap">
        <div>
          <div className="text-sm font-semibold text-ink">Execution</div>
          <p className="text-xs text-muted mt-1 max-w-xl leading-relaxed">
            {lang === 'c17'
              ? notes?.stdinSupported || resultLang === 'c17'
                ? notes?.ioNote || C17_IO_NOTE
                : C17_IO_NOTE
              : notes?.ioNote || CMINOR_IO_NOTE}
          </p>
        </div>
        <div className="flex gap-1.5">
          <button type="button" className="toolbar-btn" onClick={copyOutput} disabled={!result && !networkError}>
            <ClipboardCopy size={14} />
            {copied ? 'Copied' : 'Copy Output'}
          </button>
          <button
            type="button"
            className="toolbar-btn"
            onClick={() => setCleared(true)}
            disabled={!ex && !networkError}
          >
            <Eraser size={14} />
            Clear
          </button>
        </div>
      </div>

      {lang === 'c17' ? (
        <div className="rounded-xl border border-line bg-surface p-3 shadow-panel">
          <label
            htmlFor="stdin-input"
            className="flex items-center justify-between gap-2 text-[10px] uppercase tracking-[0.12em] text-muted font-semibold mb-2"
          >
            <span className="inline-flex items-center gap-1.5">
              <Keyboard size={12} />
              Input (stdin)
            </span>
            <span className={`normal-case tracking-normal font-mono ${stdinTooLarge ? 'text-[color:var(--err)]' : ''}`}>
              {stdinBytes} / {STDIN_MAX_BYTES} bytes
            </span>
          </label>
          <textarea
            id="stdin-input"
            className="w-full min-h-[5rem] resize-y rounded-lg border border-line bg-[var(--editor)] p-2 font-mono text-[12px] leading-relaxed text-ink focus:outline-none focus:ring-1 focus:ring-[color:var(--accent)]"
            spellCheck={false}
            placeholder="Text typed here is sent to the program's standard input when you press Run."
            value={stdin}
            onChange={(e) => onStdinChange?.(e.target.value)}
          />
          {stdinTooLarge ? (
            <p className="text-[11px] text-[color:var(--err)] mt-1">Input exceeds the 64 KiB limit.</p>
          ) : null}
        </div>
      ) : (
        <div className="rounded-xl border border-line bg-surface px-3 py-2 text-[11px] text-muted">
          Standard input is not available in C Minor (SRS) mode — switch to C17 (Extended) to read input.
        </div>
      )}

      {ex?.sandbox ? (
        <div className="flex flex-wrap items-center gap-1.5 text-[11px]">
          <span
            className={`status-pill border-transparent ${
              ex.sandbox === 'docker'
                ? 'bg-[var(--ok-soft)] text-[color:var(--ok)]'
                : 'bg-[var(--warn-soft)] text-[color:var(--warn)]'
            }`}
            title={ex.sandbox === 'docker' ? 'Program ran in an isolated container' : 'Program ran on the local host'}
          >
            <ShieldCheck size={12} />
            {ex.sandbox === 'docker' ? 'Docker sandbox' : 'Local (not sandboxed)'}
          </span>
          {ex.limits ? (
            <span className="status-pill bg-surface text-muted font-mono">
              {[
                ex.limits.timeoutMs != null ? `time ${fmtMs(ex.limits.timeoutMs)}` : null,
                ex.limits.memoryMb != null ? `mem ${ex.limits.memoryMb} MB` : null,
                ex.limits.cpus != null ? `cpu ${ex.limits.cpus}` : null,
                ex.limits.pids != null ? `pids ${ex.limits.pids}` : null,
              ]
                .filter(Boolean)
                .join(' · ')}
            </span>
          ) : null}
        </div>
      ) : null}

      <div
        className={`rounded-xl border px-3 py-2.5 text-xs flex items-start gap-2 ${
          banner.tone === 'ok'
            ? 'border-[color:var(--ok)]/30 bg-[var(--ok-soft)] text-[color:var(--ok)]'
            : banner.tone === 'err'
              ? 'border-[color:var(--err)]/30 bg-[var(--err-soft)] text-[color:var(--err)]'
              : banner.tone === 'warn'
                ? 'border-[color:var(--warn)]/30 bg-[var(--warn-soft)] text-[color:var(--warn)]'
                : 'border-line bg-surface text-muted'
        }`}
      >
        {banner.tone === 'ok' ? <CheckCircle2 size={14} className="mt-0.5 shrink-0" /> : null}
        {banner.tone === 'err' || banner.tone === 'warn' ? (
          <AlertTriangle size={14} className="mt-0.5 shrink-0" />
        ) : null}
        <span>{banner.text}</span>
      </div>

      <div className="grid grid-cols-2 lg:grid-cols-3 gap-2.5">
        <StatusCard label="Compilation" value={compilationStatus(result, !!busy)} tone={compileTone} />
        <StatusCard label="Runtime" value={runtimeLabel} tone={runtimeTone} />
        <StatusCard label="Compiler exit" value={String(result?.compilerExit ?? '—')} />
        <StatusCard
          label="Program exit"
          value={String(ex?.exitCode ?? result?.runtimeExit ?? '—')}
          tone={ex?.exitCode != null && ex.exitCode !== 0 ? 'warn' : undefined}
        />
        <StatusCard label="Signal" value={ex?.signal || '—'} tone={ex?.signal ? 'err' : 'muted'} />
        <StatusCard
          label="Timeout"
          value={
            ex?.timedOut
              ? `Yes${runTimeoutMs ? ` (${fmtMs(runTimeoutMs)})` : ''}`
              : runTimeoutMs
                ? `Limit ${fmtMs(runTimeoutMs)}`
                : '—'
          }
          tone={ex?.timedOut ? 'err' : 'muted'}
        />
      </div>

      <div className="rounded-xl border border-line bg-surface p-3 shadow-panel">
        <div className="flex items-center gap-2 text-[10px] uppercase tracking-[0.12em] text-muted font-semibold mb-2">
          <Timer size={12} />
          Durations
        </div>
        <div className="grid grid-cols-2 sm:grid-cols-4 gap-2 text-xs font-mono">
          <div>
            <div className="text-muted">Frontend</div>
            <div>{fmtMs(timings?.frontendMs)}</div>
          </div>
          <div>
            <div className="text-muted">LLVM + asm</div>
            <div>
              {timings?.llvmMs != null || timings?.assemblyMs != null
                ? fmtMs((timings?.llvmMs || 0) + (timings?.assemblyMs || 0))
                : '—'}
            </div>
          </div>
          <div>
            <div className="text-muted">Object + link</div>
            <div>
              {timings?.objectMs != null || timings?.linkMs != null
                ? fmtMs((timings?.objectMs || 0) + (timings?.linkMs || 0))
                : '—'}
            </div>
          </div>
          <div>
            <div className="text-muted">Runtime</div>
            <div>{fmtMs(timings?.runMs ?? ex?.durationMs)}</div>
          </div>
          <div className="col-span-2 sm:col-span-4 pt-1 border-t border-line mt-1">
            <div className="text-muted">Total pipeline</div>
            <div>{fmtMs(timings?.totalMs ?? result?.durationMs)}</div>
          </div>
        </div>
        {ex?.truncated ? (
          <p className="text-[11px] text-[color:var(--warn)] mt-2">Output was truncated by the process adapter limit.</p>
        ) : null}
      </div>

      {showConsole ? (
        <div className="rounded-xl border border-line overflow-hidden shadow-panel">
          <div className="px-3 py-2 border-b border-line bg-surface flex items-center justify-between">
            <span className="text-[10px] uppercase tracking-[0.14em] text-muted font-semibold">Output console</span>
            <span className="text-[10px] font-mono text-muted">
              exit {ex?.exitCode ?? result?.runtimeExit ?? '—'}
              {ex?.signal ? ` · ${ex.signal}` : ''}
            </span>
          </div>
          <div className="bg-[var(--editor)] font-mono text-[12px] leading-relaxed p-3 min-h-[10rem] whitespace-pre-wrap break-words">
            {consoleState === 'ready' && !busy ? (
              <span className="text-muted">$ awaiting run…</span>
            ) : null}
            {consoleState === 'pipeline_busy' && (
              <span className="text-[color:var(--warn)]">
                {busy === 'compile' ? 'compiling…' : 'pipeline running…'}
              </span>
            )}
            {consoleState === 'compile_failed' && (
              <div className="space-y-2">
                <div className="text-[color:var(--err)]">compilation failed — program was not executed</div>
                {(result?.diagnostics || []).slice(0, 8).map((d, i) => (
                  <div key={i} className="text-[color:var(--err)]">
                    [{d.category}] {d.line != null ? `${d.line}:${d.column}: ` : ''}
                    {d.message}
                  </div>
                ))}
              </div>
            )}
            {consoleState === 'network_error' && (
              <div className="text-[color:var(--err)]">{networkError}</div>
            )}
            {(consoleState === 'completed' ||
              consoleState === 'empty_stdout' ||
              consoleState === 'timeout' ||
              consoleState === 'cancelled' ||
              consoleState === 'runtime_failed' ||
              consoleState === 'stale') &&
              !cleared && (
                <div className="space-y-3">
                  <div>
                    <div className="text-muted text-[10px] uppercase tracking-wider mb-1">stdout</div>
                    {stdoutText ? (
                      <pre className="text-ink whitespace-pre-wrap break-words m-0 font-mono">{stdoutText}</pre>
                    ) : (
                      <div className="text-muted">
                        {resultLang === 'c17'
                          ? 'No standard output. Use the program exit code for the return status.'
                          : 'No standard output — C Minor has no I/O builtins; results are returned via the program exit code.'}
                      </div>
                    )}
                  </div>
                  <div>
                    <div className="text-muted text-[10px] uppercase tracking-wider mb-1">stderr</div>
                    {stderrText ? (
                      <pre className="text-[color:var(--err)] whitespace-pre-wrap break-words m-0 font-mono">{stderrText}</pre>
                    ) : (
                      <div className="text-muted">(empty)</div>
                    )}
                  </div>
                  <div className="pt-2 border-t border-line/60 text-muted">
                    process exit code: <span className="text-ink">{String(ex?.exitCode ?? result?.runtimeExit ?? '—')}</span>
                    {ex?.signal ? (
                      <>
                        {' '}
                        · signal: <span className="text-[color:var(--err)]">{ex.signal}</span>
                      </>
                    ) : null}
                  </div>
                </div>
              )}
            {cleared && <span className="text-muted">console cleared</span>}
          </div>
        </div>
      ) : null}

      {result && (result.status === 'compile_error' || result.status === 'link_error') && (result.diagnostics?.length ?? 0) > 0 ? (
        <div className="rounded-xl border border-[color:var(--err)]/30 bg-[var(--err-soft)]/40 p-3">
          <div className="text-[10px] uppercase tracking-[0.12em] text-[color:var(--err)] font-semibold mb-2">
            Compilation diagnostics
          </div>
          <p className="text-[11px] text-muted mb-2">
            Full list is also in the Diagnostics panel below. A non-zero program exit code is not automatically a
            compile failure.
          </p>
          <ul className="space-y-1.5 font-mono text-xs">
            {result.diagnostics.slice(0, 6).map((d, i) => (
              <li key={i}>
                <span className="text-[color:var(--err)]">{d.severity}</span> [{d.category}]{' '}
                {d.line != null ? `${d.line}:${d.column}: ` : ''}
                {d.message}
              </li>
            ))}
          </ul>
        </div>
      ) : null}
    </div>
  );
}
