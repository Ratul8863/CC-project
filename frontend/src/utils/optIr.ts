/** Helpers for the Extended C optimiser output (`cminorcc --lang=c17 --dump-opt-ir`). */

export const CMINOR_NO_OPT_MESSAGE = 'Optimization is not enabled in C Minor mode.';

export const CMINOR_NO_OPT_DETAIL =
  'The C Minor SRS does not require Student IR optimization. Switch to Extended C (C17) mode to explore the optional optimizer preview.';

/** Drop the `# ...` statistics header; the IR text itself is returned unchanged. */
export function stripOptHeader(text: string): string {
  return text
    .split(/\r?\n/)
    .filter((line) => !/^# (C17 Optimized IR|pass |instructions:|iterations:)/.test(line))
    .join('\n');
}

/** "constant-folding" -> "Constant folding" */
export function passLabel(name: string): string {
  const words = name.split('-').join(' ');
  return words.charAt(0).toUpperCase() + words.slice(1);
}

/** Percentage of instructions removed, or null when unknown. */
export function shrinkPercent(before: number | null, after: number | null): number | null {
  if (before === null || after === null || before <= 0) return null;
  return Math.round(((before - after) / before) * 100);
}
