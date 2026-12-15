import { useMemo, useState } from 'react';
import type { CompileResult } from '../../types/compiler';
import { StageEmpty, StagePanel } from '../../components/StagePanel';
import { WORKSPACE_TABS } from '../compiler/stageMeta';

const meta = WORKSPACE_TABS.find((t) => t.id === 'symbols')!;

function scopeLabel(scope: number | null | undefined): string {
  if (scope == null) return '—';
  if (scope === 0) return 'Global (0)';
  return `Local (${scope})`;
}

export function SymbolViewer({
  symbols,
  onNavigate,
}: {
  symbols: CompileResult['symbols'];
  onNavigate: (line: number, column: number) => void;
}) {
  const [q, setQ] = useState('');
  const [scope, setScope] = useState('ALL');
  const [showIds, setShowIds] = useState(false);
  const scopes = useMemo(
    () => ['ALL', ...Array.from(new Set(symbols.map((s) => String(s.scope))))],
    [symbols],
  );
  const filtered = symbols.filter((s) => {
    if (scope !== 'ALL' && String(s.scope) !== scope) return false;
    if (!q) return true;
    return `${s.name} ${s.kind} ${s.type} ${s.signature || ''}`.toLowerCase().includes(q.toLowerCase());
  });

  return (
    <StagePanel
      title="Symbol Table"
      description={meta.description}
      summary={
        symbols.length ? (
          <span className="text-[10px] font-mono text-muted">
            {filtered.length}/{symbols.length}
          </span>
        ) : null
      }
      details={
        <>
          <p>
            Scope <strong className="text-ink font-medium">0</strong> is the global / file scope. Higher numbers are
            nested local scopes (blocks and functions).
          </p>
          <p>
            This table describes declarations known at compile time. It does not show runtime values of variables.
          </p>
          <p>Press Analyze to populate the symbol table. Check alone does not dump symbols.</p>
        </>
      }
    >
      {!symbols.length ? (
        <StageEmpty title="No symbols yet">
          Press <span className="text-accent font-medium">Analyze</span> to run semantic analysis and list declared
          names, types, and scopes.
        </StageEmpty>
      ) : (
        <div className="h-full flex flex-col min-h-0">
          <div className="flex flex-wrap gap-2 p-2 border-b border-line text-xs bg-surface shrink-0">
            <input
              className="select-field flex-1 min-w-[8rem]"
              placeholder="Search name, kind, or type"
              value={q}
              onChange={(e) => setQ(e.target.value)}
              aria-label="Search symbols"
            />
            <select
              className="select-field"
              value={scope}
              onChange={(e) => setScope(e.target.value)}
              aria-label="Filter by scope"
            >
              {scopes.map((s) => (
                <option key={s} value={s}>
                  {s === 'ALL' ? 'All scopes' : scopeLabel(Number(s))}
                </option>
              ))}
            </select>
            <label className="inline-flex items-center gap-1.5 text-muted px-1">
              <input type="checkbox" checked={showIds} onChange={(e) => setShowIds(e.target.checked)} />
              Internal IDs
            </label>
          </div>
          <div className="flex-1 overflow-auto min-h-0">
            <table className="data-table">
              <thead>
                <tr>
                  {showIds ? <th title="Internal compiler symbol id">Internal ID</th> : null}
                  <th>Symbol Name</th>
                  <th>Symbol Kind</th>
                  <th>Data Type</th>
                  <th>Scope</th>
                  <th>Source Location</th>
                  <th>Function Signature</th>
                </tr>
              </thead>
              <tbody>
                {filtered.map((s) => (
                  <tr
                    key={s.id}
                    data-clickable={s.line != null ? 'true' : 'false'}
                    onClick={() => s.line != null && onNavigate(s.line, s.column || 1)}
                  >
                    {showIds ? (
                      <td className="text-muted max-w-[120px] truncate" title={s.id}>
                        {s.id}
                      </td>
                    ) : null}
                    <td className="font-semibold">{s.name ?? '—'}</td>
                    <td className="text-accent">{s.kind}</td>
                    <td>{s.type ?? '—'}</td>
                    <td title={String(s.scope ?? '')}>{scopeLabel(s.scope)}</td>
                    <td>
                      {s.line != null ? `${s.line}:${s.column ?? 1}` : '—'}
                    </td>
                    <td className="max-w-[16rem] truncate" title={s.signature || undefined}>
                      {s.signature || '—'}
                    </td>
                  </tr>
                ))}
              </tbody>
            </table>
          </div>
        </div>
      )}
    </StagePanel>
  );
}
