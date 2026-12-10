export function LanguagePage() {
  return (
    <div className="h-full overflow-auto p-4 sm:p-8">
      <div className="max-w-3xl mx-auto space-y-5 text-sm leading-relaxed rounded-[var(--radius)] border border-line bg-surface p-5 sm:p-8 shadow-lift">
        <div>
          <div className="text-[10px] uppercase tracking-[0.16em] text-accent font-semibold mb-2">Reference</div>
          <h1 className="text-2xl sm:text-3xl font-semibold tracking-tight">C Minor Language</h1>
          <p className="text-muted mt-2">
            Authoritative definition: <code className="font-mono text-xs">C_Minor_Compiler_SRS_v1_0.pdf</code>
          </p>
        </div>
        <section className="space-y-2">
          <h2 className="font-semibold text-base">Supported</h2>
          <ul className="list-disc pl-5 space-y-1 text-muted">
            <li>
              Types: <code className="text-ink font-mono text-xs">int</code>,{' '}
              <code className="text-ink font-mono text-xs">void</code> (return only)
            </li>
            <li>
              Control: <code className="text-ink font-mono text-xs">if/else</code>, loops,{' '}
              <code className="text-ink font-mono text-xs">break/continue/return</code>
            </li>
            <li>Arithmetic, relational, logical operators, assignment</li>
            <li>Functions with 0–6 int parameters; recursion; nested scopes</li>
          </ul>
        </section>
        <section className="space-y-2">
          <h2 className="font-semibold text-base">Not supported</h2>
          <ul className="list-disc pl-5 space-y-1 text-muted">
            <li>Preprocessor, pointers, arrays, floats, strings as values</li>
            <li>
              <code className="text-ink font-mono text-xs">++</code>, bitwise ops, ternary,{' '}
              <code className="text-ink font-mono text-xs">printf/scanf</code>
            </li>
          </ul>
        </section>
        <section className="space-y-2">
          <h2 className="font-semibold text-base">Limits</h2>
          <p className="text-muted">
            32 KiB source · 4000 tokens · 16 nest · 6 params · 64 locals/block · 2048 chars/line
          </p>
        </section>
      </div>
    </div>
  );
}
