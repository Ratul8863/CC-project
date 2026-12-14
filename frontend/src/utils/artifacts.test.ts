import { describe, expect, it } from 'vitest';
import { buildArtifactLinks } from './artifacts';

const url = (job: string, type: string) => `/api/compiler/artifacts/${job}/${type}`;

describe('buildArtifactLinks', () => {
  it('returns nothing without a job', () => {
    expect(buildArtifactLinks(null, url)).toEqual([]);
    expect(buildArtifactLinks({ jobId: '' }, url)).toEqual([]);
  });

  it('always offers the source, named by language', () => {
    expect(buildArtifactLinks({ jobId: 'j1', artifacts: [] }, url)).toEqual([
      { type: 'source', label: 'Source', href: '/api/compiler/artifacts/j1/source', filename: 'input.cm' },
    ]);
    expect(buildArtifactLinks({ jobId: 'j1', lang: 'c17' }, url)[0].filename).toBe('input.c');
  });

  it('lists available artifacts in pipeline order and skips unavailable ones', () => {
    const links = buildArtifactLinks(
      {
        jobId: 'j2',
        artifacts: [
          { type: 'executable', name: 'program', available: true },
          { type: 'assembly', name: 'output.s' },
          { type: 'object', name: 'output.o', available: false },
          { type: 'llvm_ir', name: 'output.ll' },
        ],
      },
      url,
    );
    expect(links.map((l) => l.type)).toEqual(['source', 'llvm_ir', 'assembly', 'executable']);
    expect(links[3]).toMatchObject({ filename: 'program', href: '/api/compiler/artifacts/j2/executable' });
  });
});
