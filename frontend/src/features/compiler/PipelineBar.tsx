import type { StageInfo } from '../../types/compiler';

const STAGES: { key: string; label: string; tab: string }[] = [
  { key: 'source', label: 'Source', tab: 'source' },
  { key: 'lexical', label: 'Lexical', tab: 'tokens' },
  { key: 'syntax', label: 'Syntax', tab: 'ast' },
  { key: 'semantic', label: 'Semantic', tab: 'symbols' },
  { key: 'student_ir', label: 'Student IR', tab: 'ir' },
  { key: 'llvm_ir', label: 'LLVM', tab: 'llvm' },
  { key: 'assembly', label: 'Assembly', tab: 'asm' },
  { key: 'executable', label: 'Executable', tab: 'exec' },
];

function color(status?: string) {
  if (status === 'passed') return 'border-[color:var(--ok)] text-[color:var(--ok)]';
  if (status === 'failed') return 'border-[color:var(--err)] text-[color:var(--err)]';
  if (status === 'running') return 'border-[color:var(--warn)] text-[color:var(--warn)]';
  if (status === 'skipped') return 'border-line text-muted opacity-60';
  return 'border-line text-muted';
}

export function PipelineBar({
  stages,
  onSelect,
}: {
  stages?: Record<string, StageInfo>;
  onSelect: (tab: string) => void;
}) {
  return (
    <div className="flex flex-wrap items-center gap-1 px-2 py-2 border-b border-line bg-surface overflow-x-auto">
      {STAGES.map((s, i) => (
        <div key={s.key} className="flex items-center gap-1">
          <button
            type="button"
            onClick={() => onSelect(s.tab)}
            className={`text-[11px] px-2 py-1 border ${color(stages?.[s.key]?.status)}`}
            title={stages?.[s.key]?.status || 'pending'}
          >
            {s.label}
            <span className="ml-1 opacity-70">{stages?.[s.key]?.status || 'pending'}</span>
          </button>
          {i < STAGES.length - 1 && <span className="text-muted text-[10px]">→</span>}
        </div>
      ))}
    </div>
  );
}
