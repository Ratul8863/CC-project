import { useMemo, useState } from 'react';
import type { TokenRow } from '../../types/compiler';

export function TokenViewer({
  tokens,
  onNavigate,
}: {
  tokens: TokenRow[];
  onNavigate: (line: number, column: number) => void;
}) {
  const [q, setQ] = useState('');
  const [kind, setKind] = useState('ALL');
  const kinds = useMemo(() => ['ALL', ...Array.from(new Set(tokens.map((t) => t.kind)))], [tokens]);
  const filtered = tokens.filter((t) => {
    if (kind !== 'ALL' && t.kind !== kind) return false;
    if (!q) return true;
    const hay = `${t.kind} ${t.lexeme}`.toLowerCase();
    return hay.includes(q.toLowerCase());
  });

  if (!tokens.length) {
    return (
      <div className="empty-state">
        <div className="empty-state-card">
          <div className="text-ink font-semibold mb-1">No tokens yet</div>
          <div className="text-xs leading-relaxed">
            Press <span className="text-accent font-medium">Analyze</span> to stream Flex scanner output into this table.
          </div>
        </div>
      </div>
    );
  }

  return (
    <div className="h-full flex flex-col">
      <div className="flex flex-wrap gap-2 p-2 border-b border-line text-xs bg-surface">
        <input
          className="border border-line bg-canvas rounded-md px-2.5 py-1.5 flex-1 min-w-[8rem]"
          placeholder="Search tokens"
          value={q}
          onChange={(e) => setQ(e.target.value)}
        />
        <select
          className="border border-line bg-canvas rounded-md px-2 py-1.5"
          value={kind}
          onChange={(e) => setKind(e.target.value)}
        >
          {kinds.map((k) => (
            <option key={k} value={k}>
              {k}
            </option>
          ))}
        </select>
        <span className="text-muted self-center font-mono">
          {filtered.length}/{tokens.length}
        </span>
      </div>
      <div className="flex-1 overflow-auto">
        <table className="w-full text-xs font-mono">
          <thead className="sticky top-0 bg-surface/95 backdrop-blur border-b border-line text-left">
            <tr>
              <th className="p-2.5 font-medium text-muted">#</th>
              <th className="p-2.5 font-medium text-muted">Kind</th>
              <th className="p-2.5 font-medium text-muted">Lexeme</th>
              <th className="p-2.5 font-medium text-muted">Line</th>
              <th className="p-2.5 font-medium text-muted">Col</th>
            </tr>
          </thead>
          <tbody>
            {filtered.map((t) => (
              <tr
                key={t.index}
                className="border-b border-line/70 hover:bg-[var(--accent-soft)] cursor-pointer transition"
                onClick={() => t.line != null && onNavigate(t.line, t.column || 1)}
              >
                <td className="p-2.5 text-muted">{t.index}</td>
                <td className="p-2.5 text-accent">{t.kind}</td>
                <td className="p-2.5">{t.lexeme || '∅'}</td>
                <td className="p-2.5">{t.line ?? '—'}</td>
                <td className="p-2.5">{t.column ?? '—'}</td>
              </tr>
            ))}
          </tbody>
        </table>
      </div>
    </div>
  );
}
