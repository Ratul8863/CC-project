/**
 * Parse `cminorcc --dump-tokens` output.
 * Formats:
 *   line:col\tKIND\tlexeme
 *   line:col\tINT_LIT\tvalue
 *   line:col\tEOF
 */

export function parseTokens(text) {
  const tokens = [];
  if (!text) return tokens;
  const lines = String(text).split(/\r?\n/);
  let index = 0;
  for (const raw of lines) {
    const line = raw.trimEnd();
    if (!line) continue;
    const parts = line.split('\t');
    if (parts.length < 2) continue;
    const loc = parts[0].split(':');
    const lineNo = Number(loc[0]);
    const col = Number(loc[1]);
    const kind = parts[1];
    let lexeme = parts.length >= 3 ? parts.slice(2).join('\t') : '';
    let intValue = undefined;
    if (kind === 'INT_LIT') {
      intValue = Number(lexeme);
      lexeme = String(lexeme);
    }
    if (kind === 'EOF') {
      lexeme = '';
    }
    tokens.push({
      index: index++,
      line: Number.isFinite(lineNo) ? lineNo : null,
      column: Number.isFinite(col) ? col : null,
      kind,
      lexeme,
      ...(intValue !== undefined && Number.isFinite(intValue) ? { int_value: intValue } : {}),
    });
  }
  return tokens;
}
