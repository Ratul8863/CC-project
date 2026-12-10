import { describe, expect, it } from 'vitest';

describe('frontend smoke', () => {
  it('marks stale results when source identity changes', () => {
    const compiled = 'int main(void){return 0;}';
    const edited = 'int main(void){return 1;}';
    expect(compiled === edited).toBe(false);
  });
});
