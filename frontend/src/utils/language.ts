/** Language modes offered by the Studio and file-name helpers. */
export type LangMode = 'cminor' | 'c17';

export const LANG_STORAGE_KEY = 'cminor-studio-lang';

export const LANG_LABELS: Record<LangMode, string> = {
  cminor: 'C Minor (SRS)',
  c17: 'C17 (Extended)',
};

export const LANG_SHORT: Record<LangMode, string> = {
  cminor: 'C Minor',
  c17: 'C17',
};

export function isLangMode(v: unknown): v is LangMode {
  return v === 'cminor' || v === 'c17';
}

export function extForLang(lang: LangMode): '.cm' | '.c' {
  return lang === 'c17' ? '.c' : '.cm';
}

/** Language implied by a file name: .c → C17, .cm → C Minor, otherwise null. */
export function langFromFilename(name: string): LangMode | null {
  const lower = name.toLowerCase();
  if (lower.endsWith('.cm')) return 'cminor';
  if (lower.endsWith('.c')) return 'c17';
  return null;
}

/** Give `name` the extension that matches `lang` (replacing .c / .cm if present). */
export function filenameForLang(name: string, lang: LangMode): string {
  const base = name.replace(/\.(cm|c)$/i, '') || 'untitled';
  return `${base}${extForLang(lang)}`;
}

export function loadLang(storage: Pick<Storage, 'getItem'> | null | undefined): LangMode {
  try {
    const v = storage?.getItem(LANG_STORAGE_KEY);
    return isLangMode(v) ? v : 'cminor';
  } catch {
    return 'cminor';
  }
}

export const DEFAULT_SOURCES: Record<LangMode, string> = {
  cminor: `int add(int a, int b) {
  return a + b;
}

int main(void) {
  int sum = 0;
  int i;
  for (i = 1; i <= 5; i = i + 1) {
    sum = add(sum, i);
  }
  if (sum != 15) {
    return 1;
  }
  return 0;
}
`,
  c17: `#include <stdio.h>

int main(void) {
  int a, b;
  printf("Enter two numbers: ");
  if (scanf("%d %d", &a, &b) != 2) {
    printf("invalid input\\n");
    return 1;
  }
  printf("Sum = %d\\n", a + b);
  return 0;
}
`,
};

export const DEFAULT_STDIN: Record<LangMode, string> = {
  cminor: '',
  c17: '3 4\n',
};
