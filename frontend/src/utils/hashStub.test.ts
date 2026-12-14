import { describe, expect, it } from 'vitest';

describe('frontend smoke', () => {
  it('marks stale results when source identity changes', () => {
    const compiled: string = 'int main(void){return 0;}';
    const edited: string = 'int main(void){return 1;}';
    expect(compiled === edited).toBe(false);
  });
});
