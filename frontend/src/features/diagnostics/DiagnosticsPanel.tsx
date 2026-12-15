import type { CompileResult, Diagnostic } from '../../types/compiler';

function severityClass(severity: string): string {
  if (severity === 'error') return 'text-[color:var(--err)]';
  if (severity === 'warning') return 'text-[color:var(--warn)]';
  return 'text-muted';
}

function categoryHint(category: string): string {
  const c = category.toLowerCase();
  if (c.includes('lex')) return 'Lexical';
  if (c.includes('syntax') || c.includes('parse')) return 'Syntax';
  if (c.includes('sem') || c.includes('type')) return 'Semantic';
  if (c.includes('link')) return 'Link';
  if (c.includes('run') || c.includes('exec')) return 'Runtime';
  if (c.includes('backend') || c.includes('llvm') || c.includes('codegen')) return 'Backend';
  return category;
}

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
          <div className="p-3 text-muted leading-relaxed">
            No diagnostics.
            {result?.status && result.status !== 'ok' && result.status !== 'success' ? (
              <span className="block mt-1 text-[11px]">
                Job status: <span className="font-mono text-ink">{result.status}</span>
                {result.compilerExit != null ? ` · compiler exit ${result.compilerExit}` : ''}
              </span>
            ) : null}
          </div>
        ) : (
          diagnostics.map((d, i) => (
            <button
              key={i}
              type="button"
              className="w-full text-left px-3 py-2.5 border-b border-line/80 hover:bg-[var(--surface-2)] transition"
              onClick={() => d.line != null && onNavigate(d.line, d.column || 1)}
              title={d.raw || d.message}
            >
              <div className="flex flex-wrap items-baseline gap-x-2 gap-y-0.5">
                <span className={`font-semibold uppercase tracking-wide text-[10px] ${severityClass(d.severity)}`}>
                  {d.severity}
                </span>
                <span className="text-accent font-mono text-[11px]">[{categoryHint(d.category)}]</span>
                {d.line != null ? (
                  <span className="font-mono text-muted text-[11px]">
                    line {d.line}, col {d.column ?? 1}
                  </span>
                ) : null}
              </div>
              <div className="mt-1 text-ink leading-relaxed">{d.message}</div>
              {d.category && categoryHint(d.category) !== d.category ? (
                <div className="mt-0.5 font-mono text-[10px] text-muted">code: {d.category}</div>
              ) : null}
            </button>
          ))
        )}
      </div>
    </div>
  );
}
