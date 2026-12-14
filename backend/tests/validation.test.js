import { describe, it, before, after } from 'node:test';
import assert from 'node:assert/strict';
import http from 'node:http';
import { createApp } from '../src/app.js';
import { validateLang, validateStdin } from '../src/services/compilerService.js';
import { config } from '../src/config/index.js';

describe('lang / stdin validation', () => {
  it('defaults lang to cminor and accepts c17', () => {
    assert.equal(validateLang(undefined), 'cminor');
    assert.equal(validateLang(''), 'cminor');
    assert.equal(validateLang('cminor'), 'cminor');
    assert.equal(validateLang('c17'), 'c17');
  });

  it('rejects unknown languages with 400 INVALID_LANG', () => {
    for (const bad of ['C17', 'rust', 42, {}, ['c17']]) {
      assert.throws(() => validateLang(bad), (e) => e.status === 400 && e.code === 'INVALID_LANG');
    }
  });

  it('accepts stdin strings up to the limit', () => {
    assert.equal(validateStdin(undefined), '');
    assert.equal(validateStdin('12 30\n'), '12 30\n');
    assert.equal(validateStdin('x'.repeat(config.maxStdinBytes)).length, config.maxStdinBytes);
  });

  it('rejects oversized or non-string stdin with 400', () => {
    assert.throws(() => validateStdin('x'.repeat(config.maxStdinBytes + 1)), (e) => e.status === 400 && e.code === 'STDIN_TOO_LARGE');
    assert.throws(() => validateStdin(5), (e) => e.status === 400);
  });
});

function post(server, urlPath, body) {
  return new Promise((resolve, reject) => {
    const payload = JSON.stringify(body);
    const req = http.request(
      {
        host: '127.0.0.1',
        port: server.address().port,
        path: urlPath,
        method: 'POST',
        headers: { 'Content-Type': 'application/json', 'Content-Length': Buffer.byteLength(payload) },
      },
      (res) => {
        const chunks = [];
        res.on('data', (c) => chunks.push(c));
        res.on('end', () => resolve({ status: res.statusCode, body: JSON.parse(Buffer.concat(chunks).toString('utf8')) }));
      },
    );
    req.on('error', reject);
    req.write(payload);
    req.end();
  });
}

describe('API request validation (no compiler needed)', () => {
  let server;
  before(async () => {
    server = await new Promise((resolve) => {
      const s = createApp().listen(0, '127.0.0.1', () => resolve(s));
    });
  });
  after(async () => {
    await new Promise((resolve) => server.close(resolve));
  });

  for (const ep of ['check', 'analyze', 'compile', 'run']) {
    it(`${ep}: invalid lang -> 400`, async () => {
      const r = await post(server, `/api/compiler/${ep}`, { source: 'int main(void) { return 0; }\n', lang: 'pascal' });
      assert.equal(r.status, 400);
      assert.equal(r.body.error.code, 'INVALID_LANG');
    });
  }

  it('run: stdin over the limit -> 400 STDIN_TOO_LARGE', async () => {
    const r = await post(server, '/api/compiler/run', {
      source: 'int main(void) { return 0; }\n',
      lang: 'c17',
      stdin: 'x'.repeat(config.maxStdinBytes + 10),
    });
    assert.equal(r.status, 400);
    assert.equal(r.body.error.code, 'STDIN_TOO_LARGE');
  });

  it('run: non-string stdin -> 400', async () => {
    const r = await post(server, '/api/compiler/run', { source: 'int main(void) { return 0; }\n', stdin: [1] });
    assert.equal(r.status, 400);
  });
});
