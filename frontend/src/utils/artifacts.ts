/**
 * Build plain download links for a job's artifacts. Each link is an ordinary
 * <a href download>, so popup blockers never drop a download (the previous
 * behaviour opened one window per file).
 */
export type ArtifactType = 'source' | 'llvm_ir' | 'assembly' | 'object' | 'executable';

export interface ArtifactLink {
  type: ArtifactType;
  label: string;
  href: string;
  filename: string;
}

interface ArtifactInput {
  jobId?: string | null;
  lang?: 'cminor' | 'c17';
  artifacts?: Array<{ type: string; name?: string; available?: boolean }> | null;
}

const ORDER: ArtifactType[] = ['source', 'llvm_ir', 'assembly', 'object', 'executable'];

const LABELS: Record<ArtifactType, string> = {
  source: 'Source',
  llvm_ir: 'LLVM IR (.ll)',
  assembly: 'Assembly (.s)',
  object: 'Object (.o)',
  executable: 'Executable',
};

function defaultName(type: ArtifactType, lang: 'cminor' | 'c17'): string {
  switch (type) {
    case 'source':
      return lang === 'c17' ? 'input.c' : 'input.cm';
    case 'llvm_ir':
      return 'output.ll';
    case 'assembly':
      return 'output.s';
    case 'object':
      return 'output.o';
    default:
      return 'program';
  }
}

export function buildArtifactLinks(
  result: ArtifactInput | null | undefined,
  artifactUrl: (jobId: string, type: string) => string,
): ArtifactLink[] {
  if (!result?.jobId) return [];
  const lang = result.lang === 'c17' ? 'c17' : 'cminor';
  const listed = new Map<string, { name?: string }>();
  for (const a of result.artifacts || []) {
    if (a && a.available !== false) listed.set(a.type, a);
  }
  // The source file exists for every job; other artifacts only when the backend lists them.
  return ORDER.filter((t) => t === 'source' || listed.has(t)).map((type) => ({
    type,
    label: LABELS[type],
    href: artifactUrl(result.jobId as string, type),
    filename: listed.get(type)?.name || defaultName(type, lang),
  }));
}
