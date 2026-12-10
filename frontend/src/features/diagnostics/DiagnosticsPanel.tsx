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
      <div className="flex-1 overflow-auto">
        {diagnostics.length === 0 ? (
          <div className="p-3 text-muted">No diagnostics.</div>
        ) : (
          diagnostics.map((d, i) => (
            <button
              key={i}
              type="button"
              className="w-full text-left px-3 py-2.5 border-b border-line/80 hover:bg-[var(--surface-2)] font-mono transition"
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
          <div className="p-3 border-t border-line font-mono whitespace-pre-wrap bg-[var(--surface-2)]/40">
            <div className="text-muted mb-1">Execution</div>
            <div>
              exit={result.execution.exitCode} timedOut={String(result.execution.timedOut)} duration=
              {result.execution.durationMs}ms
            </div>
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
