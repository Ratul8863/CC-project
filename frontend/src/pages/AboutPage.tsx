export function AboutPage() {
  return (
    <div className="h-full overflow-auto p-4 sm:p-8">
      <div className="max-w-3xl mx-auto space-y-5 text-sm leading-relaxed rounded-[var(--radius)] border border-line bg-surface p-5 sm:p-8 shadow-lift">
        <div>
          <div className="text-[10px] uppercase tracking-[0.16em] text-accent font-semibold mb-2">Project</div>
          <h1 className="text-2xl sm:text-3xl font-semibold tracking-tight">About the Compiler</h1>
        </div>
        <p className="text-muted">
          C Minor Compiler Studio is an optional visualization layer around a student-owned C Minor compiler. The academic
          deliverable remains the independent <code className="font-mono text-xs text-ink">cminorcc</code> CLI.
        </p>
        <section className="space-y-2">
          <h2 className="font-semibold text-base">Pipeline</h2>
          <pre className="border border-line bg-[var(--surface-2)] rounded-xl p-4 text-xs font-mono overflow-auto">{`Source → Flex → Bison/AST → Semantics → Student TAC → LLVM IR → llc → .s → gcc → ELF`}</pre>
        </section>
        <section className="space-y-2">
          <h2 className="font-semibold text-base">Roles</h2>
          <ul className="list-disc pl-5 space-y-1 text-muted">
            <li>Flex / Bison — canonical Linux frontend</li>
            <li>Student TAC — course IR, independent of LLVM</li>
            <li>LLVM llc — assembly backend only</li>
            <li>GCC — assembles/links generated assembly (never compiles .cm as C)</li>
            <li>React + Express — presentation and job orchestration only</li>
          </ul>
        </section>
        <section className="space-y-2">
          <h2 className="font-semibold text-base">Security</h2>
          <p className="text-muted">
            Trusted local demonstration on localhost. Docker alone is not a complete public sandbox.
          </p>
        </section>
      </div>
    </div>
  );
}
