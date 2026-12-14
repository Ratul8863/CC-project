import { describe, it } from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { parseOptStats } from '../src/services/compilerService.js';
import { parseStudentIr } from '../src/compiler/parsers/ir.js';

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..', '..');
const BIN = ['cminorcc.exe', 'cminorcc']
  .map((n) => path.join(ROOT, n))
  .find((p) => fs.existsSync(p) && (process.platform === 'win32') === p.endsWith('.exe'));

describe('C17 optimizer output (--dump-opt-ir)', () => {
  it('parses the pass statistics header', () => {
    const text = [
      '# C17 Optimized IR (--opt)',
      '# pass constant-folding: 2',
      '# pass dead-store-elimination: 1',
      '# instructions: 6 -> 1',
      '# iterations: 2',
      '# C17 Student IR',
      'func i32 @main(void) {',
      '  locals: ',
      'entry:',
      '  ret i32 16',
      '}',
    ].join('\n');
    const st = parseOptStats(text);
    assert.deepEqual(st.passes, [
      { name: 'constant-folding', count: 2 },
      { name: 'dead-store-elimination', count: 1 },
    ]);
    assert.equal(st.instructionsBefore, 6);
    assert.equal(st.instructionsAfter, 1);
    assert.equal(st.iterations, 2);
    assert.equal(parseStudentIr(text).functions[0].name, 'main');
  });

  (BIN ? it : it.skip)('real compiler folds int x=2*8; return x+0; to ret i32 16', () => {
    const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'optir-'));
    try {
      const src = path.join(dir, 'fold.c');
      fs.writeFileSync(src, 'int main(void){int x=2*8; return x+0;}\n');
      const r = spawnSync(BIN, ['--lang=c17', '--dump-opt-ir', src], { encoding: 'utf8' });
      assert.equal(r.status, 0, r.stderr);
      const st = parseOptStats(r.stdout);
      assert.ok(st.passes.find((p) => p.name === 'constant-folding').count >= 1);
      assert.ok(st.instructionsAfter < st.instructionsBefore);
      assert.match(r.stdout, /ret i32 16/);

      const cm = path.join(dir, 'fold.cm');
      fs.writeFileSync(cm, 'int main(void){ return 0; }\n');
      const bad = spawnSync(BIN, ['--dump-opt-ir', cm], { encoding: 'utf8' });
      assert.equal(bad.status, 2);
      assert.match(bad.stderr, /COMMAND_ERROR/);
      assert.match(bad.stderr, /not part of the C Minor SRS baseline/);
    } finally {
      fs.rmSync(dir, { recursive: true, force: true });
    }
  });
});
