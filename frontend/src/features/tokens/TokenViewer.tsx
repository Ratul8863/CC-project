import { useMemo, useState } from 'react';
import type { TokenRow } from '../../types/compiler';
import { StageEmpty, StagePanel } from '../../components/StagePanel';
import { WORKSPACE_TABS } from '../compiler/stageMeta';

const meta = WORKSPACE_TABS.find((t) => t.id === 'tokens')!;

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
    <StagePanel
      title="Tokens"
      description={meta.description}
      summary={
        tokens.length ? (
          <span className="text-[10px] font-mono text-muted">
            {filtered.length}/{tokens.length}
          </span>
        ) : null
      }
      details={
        <>
          <p>
            <strong className="text-ink font-medium">Token type</strong> is the category assigned by the lexer
            (for example <code className="font-mono">KW_INT</code> or <code className="font-mono">IDENT</code>).
          </p>
          <p>
            <strong className="text-ink font-medium">Source text (lexeme)</strong> is the exact characters from your
            program. Click a row to jump to that location in the editor.
          </p>
          <p>Press Analyze to fill this table. Check only validates — it does not dump tokens.</p>
        </>
      }
    >
      {!tokens.length ? (
        <StageEmpty title="No tokens yet">
          Press <span className="text-accent font-medium">Analyze</span> to run lexical analysis and list every
          token from your source.
        </StageEmpty>
      ) : (
        <div className="h-full flex flex-col min-h-0">
          <div className="flex flex-wrap gap-2 p-2 border-b border-line text-xs bg-surface shrink-0">
            <input
              className="select-field flex-1 min-w-[8rem]"
              placeholder="Search token type or source text"
              value={q}
              onChange={(e) => setQ(e.target.value)}
              aria-label="Search tokens"
            />
            <select
              className="select-field"
              value={kind}
              onChange={(e) => setKind(e.target.value)}
              aria-label="Filter by token type"
            >
              {kinds.map((k) => (
                <option key={k} value={k}>
                  {k === 'ALL' ? 'All token types' : k}
                </option>
              ))}
            </select>
          </div>
          <div className="flex-1 overflow-auto min-h-0">
            <table className="data-table">
              <thead>
                <tr>
                  <th title="Position in the token stream">Index</th>
                  <th title="Lexer category for this token">Token Type</th>
                  <th title="Exact characters from the source (lexeme)">Source Text</th>
                  <th>Line</th>
                  <th>Column</th>
                </tr>
              </thead>
              <tbody>
                {filtered.map((t) => (
                  <tr
                    key={t.index}
                    data-clickable={t.line != null ? 'true' : 'false'}
                    onClick={() => t.line != null && onNavigate(t.line, t.column || 1)}
                  >
                    <td className="text-muted">{t.index}</td>
                    <td className="text-accent">{t.kind}</td>
                    <td>{t.lexeme || '∅'}</td>
                    <td>{t.line ?? '—'}</td>
                    <td>{t.column ?? '—'}</td>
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
