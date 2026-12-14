/**
 * Parse cminorcc stderr diagnostics.
 * Format: path:line:col: severity [CATEGORY]: message
 */

const DIAG_RE =
  // Path may carry a Windows drive prefix (C:\\...\\input.cm) when cminorcc runs natively on Windows.
  /^(?:((?:[A-Za-z]:)?[^:\n]+):(\d+):(\d+):\s+)?(error|warning|note|info)\s+\[([A-Z0-9_]+)\]:\s*(.*)$/;

export function parseDiagnostics(stderrText) {
  const items = [];
  if (!stderrText) return items;
  const lines = String(stderrText).split(/\r?\n/);
  for (const line of lines) {
    const m = line.match(DIAG_RE);
    if (!m) continue;
    items.push({
      severity: m[4],
      category: m[5],
      path: m[1] || null,
      line: m[2] ? Number(m[2]) : null,
      column: m[3] ? Number(m[3]) : null,
      message: m[6] || '',
      raw: line,
    });
  }
  return items;
}
