// Parallel isolation stress: 4 rounds x 8 concurrent runs, each must return its own result.
// Usage: node scripts/api_stress.mjs <baseUrl>
const B = process.argv[2] || 'http://127.0.0.1:3008';
let bad = 0, tot = 0;
for (let round = 0; round < 4; round++) {
  const ks = [...Array(8)].map((_, i) => round * 8 + i + 1);
  const rs = await Promise.all(ks.map((k) => fetch(B + '/api/compiler/run', {
    method: 'POST', headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify({ source: `int f(int x) { return x * 2; }\nint main(void) { return f(${k}); }\n` }),
  }).then((r) => r.json())));
  rs.forEach((r, i) => {
    tot++;
    if (!r.result) { bad++; console.log('NORESULT', JSON.stringify(r).slice(0, 160)); return; }
    if (r.result.runtimeExit !== ks[i] * 2) { bad++; console.log('MISMATCH', ks[i] * 2, r.result.runtimeExit, r.result.status); }
  });
}
console.log(`STRESS: ${tot - bad}/${tot} parallel runs returned their own result`);
process.exitCode = bad ? 1 : 0;
