export function LanguagePage() {
  return (
    <div className="h-full overflow-auto p-6 max-w-3xl mx-auto space-y-4 text-sm leading-relaxed">
      <h1 className="text-xl font-semibold">C Minor Language Reference</h1>
      <p className="text-muted">
        Authoritative definition: <code>C_Minor_Compiler_SRS_v1_0.pdf</code>. This page summarizes the supported subset for the Studio UI.
      </p>
      <section className="space-y-2">
        <h2 className="font-semibold">Supported</h2>
        <ul className="list-disc pl-5 space-y-1">
          <li>Types: <code>int</code>, <code>void</code> (return only)</li>
          <li>Control: <code>if</code>/<code>else</code>, <code>while</code>, <code>for</code>, <code>break</code>, <code>continue</code>, <code>return</code></li>
          <li>Operators: arithmetic, relational, logical <code>&&</code>/<code>||</code>/<code>!</code>, assignment</li>
          <li>Functions with 0–6 <code>int</code> parameters; recursion</li>
          <li>Nested scopes and shadowing</li>
        </ul>
      </section>
      <section className="space-y-2">
        <h2 className="font-semibold">Not supported</h2>
        <ul className="list-disc pl-5 space-y-1">
          <li>Preprocessor, line splicing, digraphs</li>
          <li>Pointers, arrays, structs, floats, chars, strings as first-class values</li>
          <li><code>++</code>/<code>--</code>, bitwise operators, ternary</li>
          <li><code>printf</code>/<code>scanf</code> and the C standard library</li>
        </ul>
      </section>
      <section className="space-y-2">
        <h2 className="font-semibold">Diagnostics</h2>
        <p>
          Categories include lexical, syntax, name, type, call, return, control-flow, unsupported-feature, resource-limit, command, and IO errors.
          Messages come from the C compiler stderr, not from the web layer.
        </p>
      </section>
      <section className="space-y-2">
        <h2 className="font-semibold">Resource limits</h2>
        <p>32 KiB source, 4000 tokens, 16 nest depth, 6 params, 64 locals/block, 2048 chars/line (see <code>--capabilities</code>).</p>
      </section>
    </div>
  );
}
