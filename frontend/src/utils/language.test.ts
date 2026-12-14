import { describe, expect, it } from 'vitest';
import { extForLang, filenameForLang, isLangMode, langFromFilename, loadLang, LANG_STORAGE_KEY } from './language';

describe('language helpers', () => {
  it('maps modes to extensions', () => {
    expect(extForLang('cminor')).toBe('.cm');
    expect(extForLang('c17')).toBe('.c');
  });
  it('infers the mode from a file name', () => {
    expect(langFromFilename('prog.c')).toBe('c17');
    expect(langFromFilename('PROG.C')).toBe('c17');
    expect(langFromFilename('demo.cm')).toBe('cminor');
    expect(langFromFilename('notes.txt')).toBeNull();
  });
  it('rewrites the extension for a mode', () => {
    expect(filenameForLang('untitled.cm', 'c17')).toBe('untitled.c');
    expect(filenameForLang('main.c', 'cminor')).toBe('main.cm');
    expect(filenameForLang('factorial', 'c17')).toBe('factorial.c');
    expect(filenameForLang('', 'cminor')).toBe('untitled.cm');
  });
  it('loads a persisted mode and defaults to C Minor', () => {
    expect(loadLang({ getItem: (k: string) => (k === LANG_STORAGE_KEY ? 'c17' : null) })).toBe('c17');
    expect(loadLang({ getItem: () => 'bogus' })).toBe('cminor');
    expect(loadLang(null)).toBe('cminor');
    expect(isLangMode('c17')).toBe(true);
    expect(isLangMode('c99')).toBe(false);
  });
});
