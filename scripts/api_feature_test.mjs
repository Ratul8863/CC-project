// Full Studio feature test against a running backend.
// Usage: node scripts/api_feature_test.mjs <baseUrl> <expected.json>
// expected.json maps example file name -> expected exit (from tests/cases_data.py POSITIVE).
import fs from 'node:fs';
const BASE = process.argv[2] || 'http://127.0.0.1:3003';
const H = { 'Content-Type': 'application/json' };
let pass = 0, fail = 0;
const fails = [];
function rec(ok, name, detail = '') {
  if (ok) pass++; else { fail++; fails.push(`${name} ${detail}`); }
  console.log(`${ok ? 'PASS' : 'FAIL'} ${name}${detail ? '  ' + detail : ''}`);
}
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
async function req(method, path, body, opts = {}) {
  for (let i = 0; i < 5; i++) {
    const r = await fetch(BASE + path, { method, headers: H, body: body === undefined ? undefined : (typeof body === 'string' ? body : JSON.stringify(body)), signal: opts.signal });
    if (r.status === 429) { await sleep(15000); continue; }
    const ct = r.headers.get('content-type') || '';
    const data = ct.includes('json') ? await r.json() : Buffer.from(await r.arrayBuffer());
    return { status: r.status, data, headers: r.headers };
  }
  throw new Error('rate limited');
}
const post = (p, b) => req('POST', p, b);
const get = (p) => req('GET', p);
const J = (r) => r.data.result || r.data;

// expected native exits per example file (tests/cases_data.py POSITIVE)
const expected = JSON.parse(fs.readFileSync(process.argv[3], 'utf8'));

// ---- 1. info endpoints
let r = await get('/api/health');
rec(r.status === 200 && r.data.ok && r.data.toolchain.cminorcc.ok && r.data.toolchain.llc.ok && r.data.toolchain.gcc.ok, 'health: cminorcc+llc+linker ready');
r = await get('/api/compiler/capabilities');
const capsText = JSON.stringify(r.data);
rec(r.status === 200 && /C Minor/.test(capsText) && /llvm/i.test(capsText), 'capabilities');
r = await get('/api/compiler/tests/summary');
rec(r.status === 200 && r.data.verification?.summary?.PASS >= 275 && r.data.verification?.summary?.FAIL === 0, 'tests/summary shows recorded suite (>=275 PASS, 0 FAIL)', JSON.stringify(r.data.verification?.summary));
r = await get('/api/compiler/examples');
const examples = r.data.examples || [];
rec(r.status === 200 && examples.length >= 10, `examples list (${examples.length})`);
r = await get('/api/compiler/examples/does-not-exist');
rec(r.status === 404, 'unknown example -> 404', `status=${r.status}`);

// ---- 2. every example: load + run
for (const ex of examples) {
  const e = await get(`/api/compiler/examples/${ex.id}`);
  const src = e.data.source ?? e.data.example?.source;
  if (e.status !== 200 || typeof src !== 'string') { rec(false, `example ${ex.id} load`, `status=${e.status}`); continue; }
  const lang = ex.lang || e.data.example?.lang || 'cminor';
  const stdin = e.data.example?.stdin ?? ex.stdin;
  const body = { source: src };
  if (lang !== 'cminor') body.lang = lang;
  if (typeof stdin === 'string') body.stdin = stdin;
  const run = J(await post('/api/compiler/run', body));
  if (lang === 'c17') {
    const out = run.execution?.stdout || '';
    rec(run.compilerExit === 0 && run.runtimeExit === 0 && out.length > 0, `example ${ex.id} (c17) runs with real stdout`,
      `status=${run.status} exit=${run.runtimeExit} stdout=${JSON.stringify(out.slice(0, 60))}${run.diagnostics?.[0] ? ' diag=' + run.diagnostics[0].message : ''}`);
    continue;
  }
  const want = expected[ex.file];
  const invalid = (ex.tags || []).includes('invalid');
  if (invalid) {
    rec(run.status === 'compile_error' && run.diagnostics.length > 0, `example ${ex.id} (invalid) rejected with diagnostics`, `${run.status} diags=${run.diagnostics?.length}`);
  } else {
    const ok = run.status === 'ok' || run.status === 'success' || run.status === 'completed' || run.runtimeExit !== null;
    rec(ok && run.compilerExit === 0 && (want === undefined || run.runtimeExit === want), `example ${ex.id} runs`, `status=${run.status} exit=${run.runtimeExit}${want !== undefined ? ' want=' + want : ''}`);
  }
}

// ---- 3. hand-written programs with independently known results
const progs = [
  ['factorial(5)=120', 'int fact(int n) { if (n <= 1) return 1; return n * fact(n - 1); }\nint main(void) { return fact(5); }\n', 120],
  ['fibonacci(10)=55', 'int fib(int n) { if (n < 2) return n; return fib(n - 1) + fib(n - 2); }\nint main(void) { return fib(10); }\n', 55],
  ['gcd(84,36)=12', 'int gcd(int a, int b) { while (b != 0) { int t = a % b; a = b; b = t; } return a; }\nint main(void) { return gcd(84, 36); }\n', 12],
  ['primes below 100 = 25', 'int isprime(int n) { int d; if (n < 2) return 0; for (d = 2; d * d <= n; d = d + 1) { if (n % d == 0) return 0; } return 1; }\nint main(void) { int c = 0; int i; for (i = 0; i < 100; i = i + 1) c = c + isprime(i); return c; }\n', 25],
  ['-7/2 truncates to -3 (exit 253)', 'int main(void) { int a = -7; return a / 2; }\n', 253],
  ['-7%2 = -1 (exit 255)', 'int main(void) { int a = -7; return a % 2; }\n', 255],
  ['precedence 2+3*4-10/2 = 9', 'int main(void) { return 2 + 3 * 4 - 10 / 2; }\n', 9],
  ['short-circuit skips call', 'int g(void) { return 1 / 0 + 1; }\nint main(void) { int z = 0; if (z && g()) return 1; if (1 || g()) return 7; return 0; }\n', 7],
  ['break/continue sum of odds <20 skipping >15 = 64', 'int main(void) { int s = 0; int i = 0; while (1) { i = i + 1; if (i > 15) break; if (i % 2 == 0) continue; s = s + i; } return s; }\n', 64],
  ['six params', 'int f(int a, int b, int c, int d, int e, int g) { return a + 2*b + 3*c + 4*d + 5*e + 6*g; }\nint main(void) { return f(1,1,1,1,1,1); }\n', 21],
  ['shadowing', 'int main(void) { int x = 1; { int x = 5; x = x + 1; } return x; }\n', 1],
  ['mutual recursion even(10)', 'int odd(int n);\nint even(int n) { if (n == 0) return 1; return odd(n - 1); }\nint odd(int n) { if (n == 0) return 0; return even(n - 1); }\nint main(void) { return even(10) * 10 + odd(7); }\n', 11],
  ['void function + nested for', 'void nop(void) { return; }\nint main(void) { int s = 0; int i; int j; for (i = 0; i < 4; i = i + 1) for (j = 0; j < 3; j = j + 1) s = s + 1; nop(); return s; }\n', 12],
  ['left-to-right args', 'int sub(int a, int b) { return a - b; }\nint main(void) { int x = 10; return sub(x = x + 1, x = x * 2); }\n', 245],
  ['comments + CRLF', '/* block */ int main(void) {\r\n  // line\r\n  return 42;\r\n}\r\n', 42],
];
for (const [name, src, want] of progs) {
  const run = J(await post('/api/compiler/run', { source: src }));
  rec(run.runtimeExit === want, `run: ${name}`, `status=${run.status} exit=${run.runtimeExit} want=${want}`);
}

// ---- 4. errors: stage attribution + diagnostics with real positions
const errs = [
  ['printf string literal', 'int main(void) {\n    printf("Hello World");\n    return 0;\n}\n', 'lexical', 'UNSUPPORTED_FEATURE', 2, 12],
  ['#include', '#include <stdio.h>\nint main(void) { return 0; }\n', 'lexical', 'UNSUPPORTED_PREPROCESSING_DIRECTIVE', 1, 1],
  ['x++', 'int main(void) {\n  int x = 1;\n  x++;\n  return 0;\n}\n', 'lexical', 'UNSUPPORTED_FEATURE', 3, 4],
  ['float', 'int main(void) {\n  float f;\n  return 0;\n}\n', null, null, 2, null],
  ['missing semicolon', 'int main(void) {\n  int x = 1\n  return x;\n}\n', 'syntax', 'SYNTAX_ERROR', 3, 3],
  ['int *p', 'int main(void) {\n  int *p;\n  return 0;\n}\n', 'syntax', 'UNSUPPORTED_FEATURE', 2, 7],
  ['undeclared', 'int main(void) {\n  return y;\n}\n', 'semantic', 'NAME_ERROR', 2, 10],
  ['redeclared', 'int main(void) {\n  int a = 1;\n  int a = 2;\n  return a;\n}\n', 'semantic', 'NAME_ERROR', 3, 7],
  ['call before declaration', 'int main(void) { return g(); }\nint g(void) { return 0; }\n', 'semantic', 'NAME_ERROR', 1, null],
  ['wrong arg count', 'int f(int a) { return a; }\nint main(void) { return f(1, 2); }\n', 'semantic', null, 2, null],
  ['missing final return', 'int main(void) {\n  int x = 1;\n}\n', 'semantic', null, null, null],
  ['no main', 'int f(void) { return 0; }\n', 'semantic', null, null, null],
];
for (const [name, src, stage, cat, line, col] of errs) {
  for (const ep of ['check', 'run']) {
    const res = J(await post(`/api/compiler/${ep}`, { source: src }));
    const d = res.diagnostics?.[0];
    let ok = res.status === 'compile_error' && res.diagnostics?.length > 0 && res.runtimeExit === null;
    if (stage) ok = ok && res.stages?.[stage]?.status === 'failed';
    if (cat) ok = ok && d?.category === cat;
    if (line) ok = ok && d?.line === line;
    if (col) ok = ok && d?.column === col;
    const stagesStr = ['lexical', 'syntax', 'semantic'].map((s) => `${s[0]}=${res.stages?.[s]?.status}`).join(',');
    rec(ok, `${ep}: ${name} -> ${stage || '?'} ${cat || ''}`, `${stagesStr} diag=${d ? `${d.line}:${d.column} ${d.category} ${d.message}` : 'NONE'} n=${res.diagnostics?.length}`);
  }
}
// analyze returns no duplicate diagnostics
{
  const res = J(await post('/api/compiler/analyze', { source: errs[0][1] }));
  rec(res.diagnostics.length === 1 && res.stages.lexical.status === 'failed', 'analyze: lexer error reported once', `n=${res.diagnostics.length}`);
}

// ---- 5. analyze: every view populated
{
  const demo = (await get('/api/compiler/examples/complete_demo')).data;
  const src = demo.source ?? demo.example?.source;
  const a = J(await post('/api/compiler/analyze', { source: src }));
  rec(a.tokens?.length > 20, 'analyze: tokens', `n=${a.tokens?.length}`);
  rec(!!a.ast, 'analyze: AST');
  rec(a.symbols?.length > 0, 'analyze: symbols', `n=${a.symbols?.length}`);
  rec(!!a.studentIr, 'analyze: student IR');
  rec(a.cfg?.length > 0 || Object.keys(a.cfg || {}).length > 0, 'analyze: CFG');
  rec(a.stages.llvm_ir.status === 'skipped', 'analyze: front-end only (LLVM stage skipped by design)');
  const c = J(await post('/api/compiler/compile', { source: src }));
  rec(typeof c.llvmIr === 'string' && c.llvmIr.includes('define'), 'compile: LLVM IR view');
  rec(typeof c.assembly === 'string' && /main/.test(c.assembly), 'compile: assembly view');
  rec(['source','lexical','syntax','semantic','student_ir','llvm_ir','assembly','object','executable'].every((s) => c.stages[s].status === 'passed'), 'compile: all pipeline stages passed');
  const t1 = a.tokens?.find((t) => t.line > 1);
  rec(!!t1, 'analyze: tokens carry real line numbers', t1 ? `${t1.line}:${t1.column}` : '');
}

// ---- 6. compile + artifacts
{
  const c = J(await post('/api/compiler/compile', { source: progs[0][1] }));
  rec(c.compilerExit === 0 && c.artifacts?.length > 0, 'compile: artifacts listed', `status=${c.status} n=${c.artifacts?.length}`);
  for (const type of ['source', 'llvm_ir', 'assembly', 'object', 'executable']) {
    const a = await get(`/api/compiler/artifacts/${c.jobId}/${type}`);
    const len = Buffer.isBuffer(a.data) ? a.data.length : JSON.stringify(a.data).length;
    rec(a.status === 200 && len > 0, `artifact ${type}`, `status=${a.status} bytes=${len}`);
  }
  let a = await get(`/api/compiler/artifacts/${c.jobId}/passwd`);
  rec(a.status === 400, 'artifact unknown type -> 400', `status=${a.status}`);
  a = await get(`/api/compiler/artifacts/00000000-0000-0000-0000-000000000000/source`);
  rec(a.status === 404, 'artifact unknown job -> 404', `status=${a.status}`);
  a = await get(`/api/compiler/artifacts/..%2F..%2Fsrc/source`);
  rec(a.status === 404 || a.status === 400, 'artifact path traversal rejected', `status=${a.status}`);
}

// ---- 7. runtime behaviour
{
  const t0 = Date.now();
  const inf = J(await post('/api/compiler/run', { source: 'int main(void) { while (1) { } return 0; }\n' }));
  const dt = Date.now() - t0;
  rec(/timeout/i.test(inf.status) || inf.execution?.timedOut, 'run: infinite loop is killed by timeout', `status=${inf.status} ${dt}ms`);
  const dz = J(await post('/api/compiler/run', { source: 'int main(void) { int z = 0; return 5 / z; }\n' }));
  rec(dz.compilerExit === 0 && dz.status === 'run_error' && dz.execution?.signal === 'SIGFPE', 'run: divide-by-zero crash reported, server survives', `status=${dz.status} exit=${dz.runtimeExit} signal=${dz.execution?.signal} native=${dz.execution?.nativeExitCode}`);
  const h = await get('/api/health');
  rec(h.status === 200 && h.data.activeJobs === 0, 'health after runtime faults', `active=${h.data.activeJobs}`);
}

// ---- 8. request validation
{
  let v = await post('/api/compiler/check', {});
  rec(v.status === 400, 'missing source -> 400', `status=${v.status}`);
  v = await post('/api/compiler/check', { source: 42 });
  rec(v.status === 400, 'non-string source -> 400', `status=${v.status}`);
  v = await post('/api/compiler/check', '{bad json');
  rec(v.status === 400, 'malformed JSON -> 400', `status=${v.status}`);
  v = await post('/api/compiler/check', { source: 'int main(void) { return 0; }\n' + '/*' + 'x'.repeat(40000) + '*/' });
  rec(v.status === 413 || v.status === 400, 'oversized source rejected', `status=${v.status}`);
  v = await post('/api/compiler/check', { source: 'int main(void) { return 0; }\n// $(touch PWNED) `id` ; rm -rf /\n' });
  rec(J(v).status === 'ok', 'shell metacharacters in source are inert', `status=${J(v).status}`);
}

// ---- 9. cancel (client abort) + concurrency
{
  const ac = new AbortController();
  const p = fetch(BASE + '/api/compiler/run', { method: 'POST', headers: H, body: JSON.stringify({ source: 'int main(void) { while (1) { } return 0; }\n' }), signal: ac.signal }).catch((e) => e.name);
  await sleep(1200);
  ac.abort();
  await p;
  await sleep(800);
  const h = await get('/api/health');
  rec(h.data.activeJobs === 0, 'cancel: aborted run releases its job', `active=${h.data.activeJobs}`);
  const runs = await Promise.all([1, 2, 3, 4].map((k) => post('/api/compiler/run', { source: `int main(void) { return ${k * 10}; }\n` })));
  rec(runs.every((x, i) => J(x).runtimeExit === (i + 1) * 10), 'concurrency: 4 parallel runs keep their own results', runs.map((x) => J(x).runtimeExit).join(','));
}

console.log(`\nFEATURE TEST: ${pass} passed, ${fail} failed`);
if (fails.length) console.log('Failures:\n  ' + fails.join('\n  '));
process.exitCode = fail ? 1 : 0;
