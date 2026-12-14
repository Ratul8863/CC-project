import { describe, expect, it } from 'vitest';
import { formatC, sameTokens } from './formatC';

describe('formatC', () => {
  it('re-indents by brace depth', () => {
    const src = 'int main(void) {\nint x = 1;\nif (x) {\nx = 2;\n}\nreturn x;\n}\n';
    expect(formatC(src)).toBe('int main(void) {\n  int x = 1;\n  if (x) {\n    x = 2;\n  }\n  return x;\n}\n');
  });
  it('ignores braces in strings, chars and comments', () => {
    const src = 'int main(void) {\nprintf("{ %d }\\n", 1); // }\nchar c = \'}\'; /* { */\nreturn 0;\n}';
    const out = formatC(src);
    expect(out.split('\n')).toEqual([
      'int main(void) {',
      '  printf("{ %d }\\n", 1); // }',
      "  char c = '}'; /* { */",
      '  return 0;',
      '}',
    ]);
  });
  it('keeps directives at column 0, leaves block comment bodies alone and preserves tokens', () => {
    const src = '   #include <stdio.h>\nint f(void){\n/* a\n      keep me\n*/\n        return 1;}\n';
    const out = formatC(src);
    expect(out.startsWith('#include <stdio.h>\n')).toBe(true);
    expect(out).toContain('\n      keep me\n');
    expect(sameTokens(src, out)).toBe(true);
  });
  it('preserves CRLF line endings and empties blank lines', () => {
    const out = formatC('int main(void) {\r\n   \r\nreturn 0;\r\n}');
    expect(out).toBe('int main(void) {\r\n\r\n  return 0;\r\n}');
  });
  it('never goes below zero on unbalanced input', () => {
    expect(formatC('}\n}\nx;')).toBe('}\n}\nx;');
  });
});
