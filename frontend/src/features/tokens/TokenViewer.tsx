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

  return (
    <div className="h-full flex flex-col">
      <div className="flex gap-2 p-2 border-b border-line text-xs">
        <input
          className="border border-line bg-canvas px-2 py-1 flex-1"
          placeholder="Search tokens"
          value={q}
          onChange={(e) => setQ(e.target.value)}
        />
        <select className="border border-line bg-canvas px-2 py-1" value={kind} onChange={(e) => setKind(e.target.value)}>
          {kinds.map((k) => (
            <option key={k} value={k}>
              {k}
            </option>
          ))}
        </select>
        <span className="text-muted self-center">{filtered.length}/{tokens.length}</span>
      </div>
      <div className="flex-1 overflow-auto">
        <table className="w-full text-xs font-mono">
          <thead className="sticky top-0 bg-surface border-b border-line text-left">
            <tr>
              <th className="p-2">#</th>
              <th className="p-2">Kind</th>
              <th className="p-2">Lexeme</th>
              <th className="p-2">Line</th>
              <th className="p-2">Col</th>
            </tr>
          </thead>
          <tbody>
            {filtered.map((t) => (
              <tr
                key={t.index}
                className="border-b border-line hover:bg-canvas cursor-pointer"
                onClick={() => t.line != null && onNavigate(t.line, t.column || 1)}
              >
                <td className="p-2 text-muted">{t.index}</td>
                <td className="p-2 text-accent">{t.kind}</td>
                <td className="p-2">{t.lexeme || '∅'}</td>
                <td className="p-2">{t.line ?? '—'}</td>
                <td className="p-2">{t.column ?? '—'}</td>
              </tr>
            ))}
          </tbody>
        </table>
      </div>
    </div>
  );
}
