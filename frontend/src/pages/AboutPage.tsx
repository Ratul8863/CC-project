export function AboutPage() {
  return (
    <div className="h-full overflow-auto p-6 max-w-3xl mx-auto space-y-4 text-sm leading-relaxed">
      <h1 className="text-xl font-semibold">About the Compiler</h1>
      <p>
        C Minor Compiler Studio is an optional visualization layer around a student-owned C Minor compiler for a university
        Compiler Construction course. The academic deliverable remains the independent <code>cminorcc</code> CLI.
      </p>
      <section className="space-y-2">
        <h2 className="font-semibold">Pipeline</h2>
        <pre className="border border-line bg-surface p-3 text-xs font-mono overflow-auto">{`Source → Flex → Bison/AST → Semantics → Student TAC IR → LLVM IR → llc → .s → gcc → ELF`}</pre>
      </section>
      <section className="space-y-2">
        <h2 className="font-semibold">Roles</h2>
        <ul className="list-disc pl-5 space-y-1">
          <li>Flex / Bison — canonical Linux frontend</li>
          <li>Student TAC — course IR, independent of LLVM</li>
          <li>LLVM llc — assembly backend only</li>
          <li>GCC — assembles/links generated assembly (never compiles .cm as C)</li>
          <li>React + Express — presentation and job orchestration only</li>
        </ul>
      </section>
      <section className="space-y-2">
        <h2 className="font-semibold">Academic integrity</h2>
        <p>
          AI assistance used during development is disclosed in <code>docs/ai_assistance_disclosure.md</code>. Students must be
          able to explain every compiler stage.
        </p>
      </section>
      <section className="space-y-2">
        <h2 className="font-semibold">Security boundary</h2>
        <p>
          This Studio is for <strong>trusted local demonstration</strong> on localhost. It is not a public sandbox. Docker alone
          is not sufficient isolation for untrusted internet users.
        </p>
      </section>
    </div>
  );
}
