/**
 * Parse `cminorcc --dump-symbols` text.
 * Examples:
 *   function int add(int, int) scope=0 defined=true @1:1
 *   local int sum scope=2 @1:1
 *   param int a scope=1 @1:1
 * Extended C (--lang=c17) adds kinds and compact (space-free) C types:
 *   global unsigned_long counter scope=0 @2:15
 *   typedef struct_Point Point scope=0 @3:3
 *   enumconst int RED scope=0 @4:8
 */

const SYM_RE =
  /^(function|global|local|param|typedef|enumconst|struct|union|enum)\s+(\S+)\s+(\S+)(?:\s+(.+?))?\s+scope=(\d+)(?:\s+defined=(true|false))?\s+@(\d+):(\d+)\s*$/;

export function parseSymbols(text) {
  const symbols = [];
  if (!text) return symbols;
  let idx = 0;
  for (const raw of String(text).split(/\r?\n/)) {
    const line = raw.trim();
    if (!line || line.startsWith('#')) continue;
    const m = line.match(SYM_RE);
    if (!m) {
      symbols.push({
        id: `sym${idx++}`,
        raw: line,
        kind: 'unknown',
        type: null,
        name: null,
        signature: null,
        scope: null,
        defined: null,
        line: null,
        column: null,
      });
      continue;
    }
    const kind = m[1];
    const type = m[2];
    const nameOrSig = m[3];
    const rest = m[4] || '';
    let name = nameOrSig;
    let signature = null;
    if (kind === 'function') {
      // "add(int, int)" or "main(void)" was split: name=add(int,  rest=int)
      name = nameOrSig.replace(/\(.*$/, '');
      const full = `${nameOrSig}${rest ? ` ${rest}` : ''}`.trim();
      signature = full.includes('(') ? full : `${nameOrSig}${rest}`;
    }
    symbols.push({
      id: `${kind}:${name}@${m[7]}:${m[8]}#${m[5]}`,
      kind,
      type,
      name,
      signature: kind === 'function' ? signature : null,
      scope: Number(m[5]),
      defined: m[6] === undefined ? null : m[6] === 'true',
      line: Number(m[7]),
      column: Number(m[8]),
      raw: line,
    });
    idx += 1;
  }
  return symbols;
}
