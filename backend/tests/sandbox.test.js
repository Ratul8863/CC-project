import { describe, it } from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import {
  buildDockerRunArgs,
  buildDockerExecProgramArgs,
  SANDBOX_CONTAINER_PREFIX,
} from '../src/compiler/sandbox.js';

const sandbox = { memoryMb: 256, cpus: 1, pids: 64, tmpfsMb: 64, containerTtlSec: 180 };

function flagValue(argv, flag) {
  const i = argv.indexOf(flag);
  return i >= 0 ? argv[i + 1] : undefined;
}

describe('docker sandbox argv', () => {
  const argv = buildDockerRunArgs({
    jobId: 'abc-123',
    hostDir: 'C:\\jobs\\abc-123',
    image: 'cminor-runner:local',
    sandbox,
    jobsVolume: '',
  });

  it('applies every isolation and resource limit', () => {
    assert.equal(flagValue(argv, '--network'), 'none');
    assert.equal(flagValue(argv, '--memory'), '256m');
    assert.equal(flagValue(argv, '--memory-swap'), '256m');
    assert.equal(flagValue(argv, '--cpus'), '1');
    assert.equal(flagValue(argv, '--pids-limit'), '64');
    assert.equal(flagValue(argv, '--cap-drop'), 'ALL');
    assert.equal(flagValue(argv, '--security-opt'), 'no-new-privileges');
    assert.equal(flagValue(argv, '--user'), '10001:10001');
    assert.ok(argv.includes('--read-only'));
    assert.ok(argv.includes('--rm'));
    assert.match(flagValue(argv, '--tmpfs'), /^\/tmp:rw,exec,nosuid,size=64m$/);
    assert.equal(flagValue(argv, '--name'), `${SANDBOX_CONTAINER_PREFIX}abc-123`);
  });

  it('mounts only the job directory, as /job', () => {
    assert.equal(flagValue(argv, '--mount'), 'type=bind,src=C:\\jobs\\abc-123,dst=/job');
    assert.equal(argv.filter((a) => a === '--mount' || a === '-v' || a === '--volume').length, 1);
    assert.ok(!argv.some((a) => /docker\.sock/.test(a)));
  });

  it('mounts only the job sub-path of a named jobs volume', () => {
    const v = buildDockerRunArgs({ jobId: 'j1', hostDir: '/x', image: 'img', sandbox, jobsVolume: 'cminor-jobs' });
    assert.equal(flagValue(v, '--mount'), 'type=volume,src=cminor-jobs,dst=/job,volume-subpath=j1');
  });

  it('is a plain argv (no shell) ending with image + sleep ttl', () => {
    assert.deepEqual(argv.slice(-3), ['cminor-runner:local', 'sleep', '180']);
    assert.ok(argv.every((a) => typeof a === 'string'));
    assert.ok(!argv.includes('sh') && !argv.includes('-c'));
  });

  it('rejects job ids that could inject arguments or paths', () => {
    for (const bad of ['../x', 'a b', '--privileged', 'x;rm', '']) {
      assert.throws(() => buildDockerRunArgs({ jobId: bad, hostDir: '/x', image: 'i', sandbox, jobsVolume: '' }));
    }
  });

  it('runs the program under the cmrun supervisor with a timeout', () => {
    const e = buildDockerExecProgramArgs({ jobId: 'j1', timeoutMs: 5000, statusFile: '.cmrun-ab', exe: './program' });
    assert.deepEqual(e, [
      'exec', '-i',
      '-e', 'CMRUN_WRITABLE=/tmp', '-e', 'CMRUN_WRITE_DEVS=1', '-e', 'TMPDIR=/tmp',
      `${SANDBOX_CONTAINER_PREFIX}j1`, 'cmrun', '5000', '/job/.cmrun-ab', './program',
    ]);
  });
});

describe('process adapter', () => {
  it('never spawns through a shell', () => {
    const here = path.dirname(fileURLToPath(import.meta.url));
    const src = fs.readFileSync(path.join(here, '../src/compiler/processAdapter.js'), 'utf8');
    assert.match(src, /shell:\s*false/);
    assert.doesNotMatch(src, /shell:\s*true\s*[,}]/);
    assert.doesNotMatch(src, /\bexec(Sync)?\(/);
  });
});
