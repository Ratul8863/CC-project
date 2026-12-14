import { describe, it, before, after } from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import http from 'node:http';
import { createApp } from '../src/app.js';
import { config } from '../src/config/index.js';

const hasCompiler =
  process.platform !== 'win32' &&
  fs.existsSync(config.cminorccPath) &&
  !config.cminorccPath.endsWith('.exe');

function request(server, method, urlPath, body) {
  return new Promise((resolve, reject) => {
    const addr = server.address();
    const payload = body ? JSON.stringify(body) : null;
    const req = http.request(
      {
        host: '127.0.0.1',
        port: addr.port,
        path: urlPath,
        method,
        headers: payload
          ? { 'Content-Type': 'application/json', 'Content-Length': Buffer.byteLength(payload) }
          : {},
      },
      (res) => {
        const chunks = [];
        res.on('data', (c) => chunks.push(c));
        res.on('end', () => {
          const text = Buffer.concat(chunks).toString('utf8');
          let json = null;
          try {
            json = JSON.parse(text);
          } catch {
            json = text;
          }
          resolve({ status: res.statusCode, headers: res.headers, body: json });
        });
      },
    );
    req.on('error', reject);
    if (payload) req.write(payload);
    req.end();
  });
}

describe('API integration', () => {
  let server;

  before(async () => {
    const app = createApp();
    server = await new Promise((resolve) => {
      const s = app.listen(0, '127.0.0.1', () => resolve(s));
    });
  });

  after(async () => {
    await new Promise((resolve) => server.close(resolve));
  });

  it('GET /api/health', async () => {
    const res = await request(server, 'GET', '/api/health');
    assert.ok([200, 503].includes(res.status));
    assert.equal(typeof res.body.ok, 'boolean');
    assert.ok(res.body.toolchain);
  });

  it('GET /api/compiler/tests/summary reads artifacts', async () => {
    const res = await request(server, 'GET', '/api/compiler/tests/summary');
    assert.equal(res.status, 200);
    assert.equal(res.body.ok, true);
    assert.ok(res.body.verification);
  });

  it('rejects invalid JSON body', async () => {
    const res = await request(server, 'POST', '/api/compiler/check', { nope: 1 });
    assert.equal(res.status, 400);
    assert.equal(res.body.ok, false);
  });

  it('rejects oversized source', async () => {
    const source = 'a'.repeat(config.maxSourceBytes + 10);
    const res = await request(server, 'POST', '/api/compiler/check', { source });
    assert.equal(res.status, 413);
  });

  it('rejects path traversal artifact type job', async () => {
    const res = await request(server, 'GET', '/api/compiler/artifacts/../etc/llvm_ir');
    assert.ok([400, 404].includes(res.status));
  });

  (hasCompiler ? it : it.skip)('capabilities + examples + compile + run', async () => {
    const caps = await request(server, 'GET', '/api/compiler/capabilities');
    assert.equal(caps.status, 200);
    assert.ok(caps.body.capabilities.text.includes('cminorcc'));

    const examples = await request(server, 'GET', '/api/compiler/examples');
    assert.equal(examples.status, 200);
    assert.ok(examples.body.examples.length > 0);

    const demoPath = path.join(config.examplesDir, 'complete_demo.cm');
    const source = fs.readFileSync(demoPath, 'utf8');

    const analyze = await request(server, 'POST', '/api/compiler/analyze', { source });
    assert.equal(analyze.status, 200);
    assert.equal(analyze.body.ok, true);
    assert.ok(analyze.body.result.tokens.length > 0);
    assert.ok(analyze.body.result.ast.nodes.length > 0);
    assert.ok(analyze.body.result.symbols.length > 0);
    assert.ok(analyze.body.result.studentIr.text.includes('func'));
    assert.ok(analyze.body.result.cfg.length >= 1);

    const run = await request(server, 'POST', '/api/compiler/run', { source });
    assert.equal(run.status, 200);
    assert.equal(run.body.ok, true);
    assert.equal(run.body.result.compilerExit, 0);
    assert.equal(run.body.result.runtimeExit, 0);
    assert.ok(run.body.result.assembly);
    assert.ok(run.body.result.llvmIr);

    const bad = await request(server, 'POST', '/api/compiler/check', {
      source: 'int main(void) { break; return 0; }\n',
    });
    assert.equal(bad.status, 200);
    assert.equal(bad.body.ok, false);
    assert.ok(bad.body.result.diagnostics.length > 0);

    const early = await request(server, 'POST', '/api/compiler/run', {
      source: fs.readFileSync(path.join(config.examplesDir, 'p_early_return.cm'), 'utf8'),
    });
    assert.equal(early.status, 200);
    assert.equal(early.body.result.compilerExit, 0);
    assert.equal(early.body.result.runtimeExit, 1);
    // Non-zero program exit is still a successful pipeline (`ok`), not a crash.
    assert.equal(early.body.ok, true);
    assert.equal(early.body.result.status, 'ok');
    assert.equal(early.body.result.execution.outcome, 'finished');
    assert.equal(early.body.result.execution.stdout, '');
    assert.ok(early.body.result.timings);
    assert.ok(early.body.result.languageNotes);
    assert.equal(early.body.result.languageNotes.stdoutSupported, false);

    const syntax = await request(server, 'POST', '/api/compiler/run', {
      source: 'int main(void) { return 0\n',
    });
    assert.equal(syntax.status, 200);
    assert.equal(syntax.body.ok, false);
    assert.equal(syntax.body.result.status, 'compile_error');
    assert.equal(syntax.body.result.stages.run.status, 'skipped');
    assert.equal(syntax.body.result.execution, null);

    const infinite = await request(server, 'POST', '/api/compiler/run', {
      source: 'int main(void) { while (1) { } return 0; }\n',
    });
    assert.equal(infinite.status, 200);
    assert.equal(infinite.body.ok, false);
    assert.equal(infinite.body.result.status, 'run_timeout');
    assert.equal(infinite.body.result.execution.timedOut, true);
    assert.equal(infinite.body.result.execution.outcome, 'timeout');

    // Consecutive runs must not leak stale job ids / exit codes across requests.
    const zero = await request(server, 'POST', '/api/compiler/run', {
      source: 'int main(void) { return 0; }\n',
    });
    const nonzero = await request(server, 'POST', '/api/compiler/run', {
      source: 'int main(void) { return 7; }\n',
    });
    assert.equal(zero.body.result.runtimeExit, 0);
    assert.equal(nonzero.body.result.runtimeExit, 7);
    assert.notEqual(zero.body.result.jobId, nonzero.body.result.jobId);

    assert.ok(caps.body.languageNotes);
    assert.equal(caps.body.languageNotes.stdoutSupported, false);
  });

  (hasCompiler ? it : it.skip)('analyze returns optimized IR for C17 only', async () => {
    const c17 = await request(server, 'POST', '/api/compiler/analyze', {
      source: 'int main(void){int x=2*8; return x+0;}\n',
      lang: 'c17',
    });
    assert.equal(c17.status, 200);
    const opt = c17.body.result.optimizedIr;
    assert.ok(opt && opt.text.includes('ret i32 16'));
    assert.ok(opt.stats.instructionsAfter < opt.stats.instructionsBefore);
    assert.ok(opt.stats.passes.some((p) => p.name === 'constant-folding' && p.count > 0));

    const cm = await request(server, 'POST', '/api/compiler/analyze', { source: 'int main(void){ return 0; }\n' });
    assert.equal(cm.status, 200);
    assert.equal(cm.body.result.optimizedIr, null);
  });

  it('process tracker cancels only registered children', async () => {
    const { createProcessTracker } = await import('../src/compiler/processTracker.js');
    const tracker = createProcessTracker();
    let killed = 0;
    const fake = {
      kill() {
        killed += 1;
      },
      once() {},
    };
    tracker.add(fake);
    tracker.cancel('test');
    assert.equal(tracker.cancelled, true);
    assert.equal(killed, 1);
    // Second cancel is idempotent and must not throw.
    tracker.cancel('again');
    assert.equal(killed, 1);
  });
});
