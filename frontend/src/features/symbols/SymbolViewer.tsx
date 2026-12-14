import { useMemo, useState } from 'react';
import type { CompileResult } from '../../types/compiler';

export function SymbolViewer({
  symbols,
  onNavigate,
}: {
  symbols: CompileResult['symbols'];
  onNavigate: (line: number, column: number) => void;
}) {
  const [q, setQ] = useState('');
  const [scope, setScope] = useState('ALL');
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
    <div className="h-full flex flex-col">
      <div className="flex gap-2 p-2 border-b border-line text-xs">
        <input
          className="border border-line bg-canvas px-2 py-1 flex-1"
          placeholder="Search symbols"
          value={q}
          onChange={(e) => setQ(e.target.value)}
        />
        <select className="border border-line bg-canvas px-2 py-1" value={scope} onChange={(e) => setScope(e.target.value)}>
          {scopes.map((s) => (
            <option key={s} value={s}>
              scope {s}
            </option>
          ))}
        </select>
      </div>
      <div className="flex-1 overflow-auto">
        <table className="w-full text-xs font-mono">
          <thead className="sticky top-0 bg-surface border-b border-line text-left">
            <tr>
              <th className="p-2">ID</th>
              <th className="p-2">Name</th>
              <th className="p-2">Kind</th>
              <th className="p-2">Type</th>
              <th className="p-2">Scope</th>
              <th className="p-2">Loc</th>
              <th className="p-2">Signature</th>
            </tr>
          </thead>
          <tbody>
            {filtered.map((s) => (
              <tr
                key={s.id}
                className="border-b border-line hover:bg-canvas cursor-pointer"
                onClick={() => s.line != null && onNavigate(s.line, s.column || 1)}
              >
                <td className="p-2 text-muted max-w-[140px] truncate" title={s.id}>
                  {s.id}
                </td>
                <td className="p-2">{s.name ?? (s as { raw?: string }).raw ?? '—'}</td>
                <td className="p-2 text-accent">{s.kind}</td>
                <td className="p-2">{s.type}</td>
                <td className="p-2">{s.scope}</td>
                <td className="p-2">
                  {s.line}:{s.column}
                </td>
                <td className="p-2">{s.signature || '—'}</td>
              </tr>
            ))}
          </tbody>
        </table>
      </div>
    </div>
  );
}
