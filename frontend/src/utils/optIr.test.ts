import { describe, expect, it } from 'vitest';
import { passLabel, shrinkPercent, stripOptHeader } from './optIr';

describe('optimized IR helpers', () => {
  it('strips only the statistics header', () => {
    const text = [
      '# C17 Optimized IR (--opt)',
      '# pass constant-folding: 2',
      '# instructions: 6 -> 1',
      '# iterations: 2',
      '# C17 Student IR',
      'func i32 @main(void) {',
      '  ret i32 16',
      '}',
    ].join('\n');
    expect(stripOptHeader(text)).toBe('# C17 Student IR\nfunc i32 @main(void) {\n  ret i32 16\n}');
  });
  it('formats pass names and shrink percentage', () => {
    expect(passLabel('common-subexpression-elimination')).toBe('Common subexpression elimination');
    expect(shrinkPercent(6, 1)).toBe(83);
    expect(shrinkPercent(null, 1)).toBeNull();
    expect(shrinkPercent(0, 0)).toBeNull();
  });
});
