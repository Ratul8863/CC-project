import { describe, it, before, after } from 'node:test';
import assert from 'node:assert/strict';
import http from 'node:http';
import os from 'node:os';
import fs from 'node:fs/promises';
import path from 'node:path';
import {
  normalizeProgramInput,
  applyCmrunStatus,
  buildRemoteRequest,
  RemoteExecutor,
} from '../src/compiler/sandbox.js';
import { runProcess } from '../src/compiler/processAdapter.js';

describe('program stdin normalization (UTF-8 BOM)', () => {
  it('strips a leading U+FEFF from string input', () => {
    assert.equal(normalizeProgramInput('﻿20 22\n'), '20 22\n');
  });
  it('strips EF BB BF from buffer input', () => {
    const out = normalizeProgramInput(Buffer.from([0xef, 0xbb, 0xbf, 0x34, 0x32]));
    assert.equal(Buffer.from(out).toString('latin1'), '42');
  });
  it('leaves ordinary input (and inner U+FEFF) untouched', () => {
    assert.equal(normalizeProgramInput('1 2\n'), '1 2\n');
    assert.equal(normalizeProgramInput('a﻿b'), 'a﻿b');
    assert.equal(normalizeProgramInput(null), '');
    assert.equal(normalizeProgramInput(undefined), '');
  });
});

describe('process adapter stdin', () => {
  it('survives a child that exits without reading a large stdin (EPIPE)', async () => {
    const r = await runProcess(process.execPath, ['-e', 'process.exit(0)'], {
      timeoutMs: 10000,
      input: 'x'.repeat(4 * 1024 * 1024),
    });
    assert.equal(r.exitCode, 0);
    assert.equal(r.spawnError, false);
  });

  it('delivers stdin bytes exactly (no BOM added, newline optional)', async () => {
    const echo = "let b=[];process.stdin.on('data',c=>b.push(c)).on('end',()=>process.stdout.write(Buffer.concat(b).toString('hex')))";
    const r = await runProcess(process.execPath, ['-e', echo], { timeoutMs: 10000, input: '20 22' });
    assert.equal(r.stdout, Buffer.from('20 22').toString('hex'));
  });
});

describe('cmrun status mapping', () => {
  const base = { exitCode: 0, stdout: '', stderr: '', timedOut: false, cancelled: false };
  it('maps exit, signal, timeout and errors', () => {
    assert.equal(applyCmrunStatus(base, 'exit 3').exitCode, 3);
    assert.equal(applyCmrunStatus(base, 'signal 11').signal, 'SIGSEGV');
    const t = applyCmrunStatus(base, 'timeout');
    assert.equal(t.timedOut, true);
    assert.equal(t.signal, 'SIGKILL');
    const e = applyCmrunStatus(base, 'error fork failed');
    assert.equal(e.spawnError, true);
    assert.equal(e.error, 'error fork failed');
  });
});

describe('remote executor (runner sidecar protocol)', () => {
  let server;
  let url;
  let dir;
  const seen = [];

  before(async () => {
    dir = await fs.mkdtemp(path.join(os.tmpdir(), 'cminor-remote-'));
    await fs.writeFile(path.join(dir, 'input.c'), 'int main(void){return 0;}');
    server = http.createServer(async (req, res) => {
      const chunks = [];
      for await (const c of req) chunks.push(c);
      const body = JSON.parse(Buffer.concat(chunks).toString('utf8'));
      seen.push(body);
      let reply;
      if (body.cmd === 'cminorcc') {
        reply = {
          status: 'exit 0', stdout: '', stderr: '', durationMs: 5,
          files: {
            'output.s': Buffer.from('.text\n').toString('base64'),
            '../escape.txt': Buffer.from('x').toString('base64'),
          },
        };
      } else if (body.cmd === 'run') {
        const input = Buffer.from(body.input || '', 'base64').toString('utf8');
        reply = body.timeoutMs === 1
          ? { status: 'timeout', stdout: '', stderr: '', durationMs: 1, files: {} }
          : { status: 'exit 7', stdout: `got:${input}`, stderr: '', durationMs: 3, files: {} };
      } else {
        res.writeHead(400, { 'content-type': 'application/json' });
        res.end(JSON.stringify({ error: 'unknown cmd' }));
        return;
      }
      res.writeHead(200, { 'content-type': 'application/json' });
      res.end(JSON.stringify(reply));
    });
    await new Promise((r) => server.listen(0, '127.0.0.1', r));
    url = `http://127.0.0.1:${server.address().port}`;
  });

  after(async () => {
    server.close();
    await fs.rm(dir, { recursive: true, force: true });
  });

  it('builds a JSON body with argv arrays and base64 stdin', () => {
    const b = buildRemoteRequest({ cmd: 'run', exe: 'program', input: 'hi', timeoutMs: 5, files: {} });
    assert.equal(b.input, Buffer.from('hi').toString('base64'));
    assert.deepEqual(b.args, []);
  });

  it('ships job files, writes back outputs and rejects path escapes', async () => {
    const ex = new RemoteExecutor({ dir, runnerUrl: url });
    const r = await ex.cminorcc(['--lang=c17', 'input.c', '-o', 'output.s']);
    assert.equal(r.exitCode, 0);
    assert.equal(r.ok, true);
    const sent = seen.at(-1);
    assert.deepEqual(sent.args, ['--lang=c17', 'input.c', '-o', 'output.s']);
    assert.ok(sent.files['input.c']);
    assert.equal(await fs.readFile(path.join(dir, 'output.s'), 'utf8'), '.text\n');
    await assert.rejects(fs.access(path.join(dir, '..', 'escape.txt')));
  });

  it('runs the program with BOM-free stdin and maps exit status', async () => {
    const ex = new RemoteExecutor({ dir, runnerUrl: url });
    const r = await ex.runProgram('program', { input: '﻿20 22\n', timeoutMs: 1000 });
    assert.equal(r.exitCode, 7);
    assert.equal(r.stdout, 'got:20 22\n');
  });

  it('reports a sandbox timeout', async () => {
    const ex = new RemoteExecutor({ dir, runnerUrl: url });
    const r = await ex.runProgram('program', { input: '', timeoutMs: 1 });
    assert.equal(r.timedOut, true);
    assert.equal(r.exitCode, null);
  });

  it('reports an unreachable runner as an infrastructure error', async () => {
    const ex = new RemoteExecutor({ dir, runnerUrl: 'http://127.0.0.1:9' });
    const r = await ex.runProgram('program', { timeoutMs: 1000 });
    assert.equal(r.spawnError, true);
    assert.equal(r.error, 'RUNNER_UNAVAILABLE');
  });
});
