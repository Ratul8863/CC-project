/**
 * Safe C re-indenter for the editor's Format button.
 *
 * Monaco ships no formatter for C, so this is a deliberately small, brace-based
 * re-indenter: it only rewrites the leading whitespace of each line (and empties
 * whitespace-only lines). It never adds, removes or reorders tokens, so it
 * cannot change what the program means. Lines inside a multi-line block comment
 * are left untouched; preprocessor directives are placed at column 0.
 */
export function formatC(source: string, indentUnit = '  '): string {
  const eol = source.includes('\r\n') ? '\r\n' : '\n';
  const lines = source.split(/\r?\n/);
  let depth = 0;
  let inBlockComment = false;
  const out: string[] = [];

  for (const line of lines) {
    const trimmed = line.trim();

    if (inBlockComment) {
      // Inside a multi-line comment: leave the line exactly as written.
      out.push(line.replace(/\s+$/, (m) => (trimmed ? m : '')));
      inBlockComment = scan(line, true).inBlockComment;
      continue;
    }

    if (trimmed === '') {
      out.push('');
      continue;
    }

    if (trimmed.startsWith('#')) {
      // Preprocessor directives stay at column 0.
      out.push(line.trimStart());
      continue;
    }

    // Leading closing braces dedent this line.
    let leadingClose = 0;
    for (const ch of trimmed) {
      if (ch === '}') leadingClose++;
      else break;
    }
    const level = Math.max(0, depth - leadingClose);
    out.push(indentUnit.repeat(level) + line.trimStart());

    const r = scan(line, false);
    depth = Math.max(0, depth + r.delta);
    inBlockComment = r.inBlockComment;
  }
  return out.join(eol);
}

/** Net brace depth change of a line, ignoring braces in strings, chars and comments. */
function scan(line: string, startsInComment: boolean): { delta: number; inBlockComment: boolean } {
  let delta = 0;
  let inComment = startsInComment;
  let quote: '"' | "'" | null = null;
  for (let i = 0; i < line.length; i++) {
    const c = line[i];
    const n = line[i + 1];
    if (inComment) {
      if (c === '*' && n === '/') {
        inComment = false;
        i++;
      }
      continue;
    }
    if (quote) {
      if (c === '\\') {
        i++;
      } else if (c === quote) {
        quote = null;
      }
      continue;
    }
    if (c === '/' && n === '/') break;
    if (c === '/' && n === '*') {
      inComment = true;
      i++;
      continue;
    }
    if (c === '"' || c === "'") {
      quote = c;
      continue;
    }
    if (c === '{') delta++;
    else if (c === '}') delta--;
  }
  return { delta, inBlockComment: inComment };
}

/** Token-preservation check used by tests: same text once all whitespace is removed. */
export function sameTokens(a: string, b: string): boolean {
  return a.replace(/\s+/g, '') === b.replace(/\s+/g, '');
}
