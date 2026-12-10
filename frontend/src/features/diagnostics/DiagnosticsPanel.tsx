import type { CompileResult, Diagnostic } from '../../types/compiler';

export function DiagnosticsPanel({
  diagnostics,
  result,
  onNavigate,
}: {
  diagnostics: Diagnostic[];
  result: CompileResult | null;
  onNavigate: (line: number, column: number) => void;
}) {
  return (
    <div className="h-full flex flex-col text-xs">
      <div className="px-3 py-1.5 border-b border-line bg-surface flex gap-4 text-muted">
        <span>Diagnostics {diagnostics.length}</span>
        {result && (
          <>
            <span>
              compiler exit: <strong className="text-ink">{result.compilerExit ?? '—'}</strong>
            </span>
            <span>
              runtime exit: <strong className="text-ink">{result.runtimeExit ?? '—'}</strong>
            </span>
            <span>
              status: <strong className="text-ink">{result.status}</strong>
            </span>
            <span>{result.durationMs} ms</span>
          </>
        )}
      </div>
      <div className="flex-1 overflow-auto">
        {diagnostics.length === 0 ? (
          <div className="p-3 text-muted">No diagnostics.</div>
        ) : (
          diagnostics.map((d, i) => (
            <button
              key={i}
              type="button"
              className="w-full text-left px-3 py-2 border-b border-line hover:bg-canvas font-mono"
              onClick={() => d.line != null && onNavigate(d.line, d.column || 1)}
            >
              <span
                className={
                  d.severity === 'error'
                    ? 'text-[color:var(--err)]'
                    : d.severity === 'warning'
                      ? 'text-[color:var(--warn)]'
                      : 'text-muted'
                }
              >
                {d.severity}
              </span>{' '}
              <span className="text-accent">[{d.category}]</span>{' '}
              {d.line != null ? `${d.line}:${d.column}: ` : ''}
              {d.message}
            </button>
          ))
        )}
        {result?.execution && (
          <div className="p-3 border-t border-line font-mono whitespace-pre-wrap">
            <div className="text-muted mb-1">Execution</div>
            <div>exit={result.execution.exitCode} timedOut={String(result.execution.timedOut)} duration={result.execution.durationMs}ms</div>
            {result.execution.stdout ? (
              <div className="mt-2">
                stdout:
                {'\n'}
                {result.execution.stdout}
              </div>
            ) : (
              <div className="mt-2 text-muted">stdout: (empty — C Minor has no printf)</div>
            )}
            {result.execution.stderr ? (
              <div className="mt-2">
                stderr:
                {'\n'}
                {result.execution.stderr}
              </div>
            ) : null}
          </div>
        )}
      </div>
    </div>
  );
}
