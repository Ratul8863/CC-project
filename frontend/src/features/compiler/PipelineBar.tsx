import type { StageInfo } from '../../types/compiler';
import { PIPELINE_STAGES, STAGE_STATUS_LABEL } from './stageMeta';

function tone(status?: string) {
  if (status === 'passed') return 'border-transparent bg-[var(--ok-soft)] text-[color:var(--ok)]';
  if (status === 'failed') return 'border-transparent bg-[var(--err-soft)] text-[color:var(--err)]';
  if (status === 'running') return 'border-transparent bg-[var(--warn-soft)] text-[color:var(--warn)]';
  if (status === 'skipped') return 'opacity-50';
  return 'text-muted';
}

function Dot({ status }: { status?: string }) {
  const c =
    status === 'passed'
      ? 'bg-[color:var(--ok)]'
      : status === 'failed'
        ? 'bg-[color:var(--err)]'
        : status === 'running'
          ? 'bg-[color:var(--warn)] animate-pulse'
          : status === 'skipped'
            ? 'bg-[color:var(--muted)]/25'
            : 'bg-[color:var(--muted)]/35';
  return <span className={`w-1.5 h-1.5 rounded-full shrink-0 ${c}`} aria-hidden />;
}

export function PipelineBar({
  stages,
  onSelect,
}: {
  stages?: Record<string, StageInfo>;
  onSelect: (tab: string) => void;
}) {
  return (
    <div className="px-2 sm:px-3 pb-1">
      <div className="rounded-[var(--radius)] border border-line bg-surface/90 shadow-panel px-2 py-2 overflow-x-auto">
        <div className="flex items-center gap-1 min-w-max">
          <span
            className="hidden sm:inline text-[10px] uppercase tracking-[0.14em] text-muted px-2 font-semibold"
            title="Compiler pipeline status from the last Check, Analyze, Compile, or Run response"
          >
            Pipeline
          </span>
          {PIPELINE_STAGES.map((s, i) => {
            const status = stages?.[s.key]?.status || 'pending';
            const statusLabel = STAGE_STATUS_LABEL[status] || status;
            return (
              <div key={s.key} className="flex items-center gap-1">
                <button
                  type="button"
                  onClick={() => onSelect(s.tab)}
                  className={`stage-chip ${tone(status)}`}
                  title={`${s.label} — ${statusLabel}. ${s.tooltip}`}
                  aria-label={`${s.label}: ${statusLabel}`}
                >
                  <Dot status={status} />
                  <span className="sm:hidden">{s.short}</span>
                  <span className="hidden sm:inline">{s.label}</span>
                  <span className="hidden lg:inline font-mono text-[10px] opacity-70">{statusLabel}</span>
                </button>
                {i < PIPELINE_STAGES.length - 1 && (
                  <span className="w-3 h-px bg-[var(--border-strong)] mx-0.5" aria-hidden />
                )}
              </div>
            );
          })}
        </div>
      </div>
    </div>
  );
}
