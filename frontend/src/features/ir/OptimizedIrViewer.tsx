import type { CompileResult } from '../../types/compiler';
import { CopyButton, DownloadButton, StageEmpty, StagePanel } from '../../components/StagePanel';
import {
  CMINOR_NO_OPT_DETAIL,
  CMINOR_NO_OPT_MESSAGE,
  passLabel,
  shrinkPercent,
  stripOptHeader,
} from '../../utils/optIr';
import { OPT_PASS_HELP, WORKSPACE_TABS } from '../compiler/stageMeta';

interface Props {
  lang: 'cminor' | 'c17';
  studentIr: CompileResult['studentIr'];
  optimizedIr: CompileResult['optimizedIr'];
  onSwitchToC17?: () => void;
}

/** Before/after view of the Extended C student IR optimiser dump (`--dump-opt-ir`). */
export function OptimizedIrViewer({ lang, studentIr, optimizedIr, onSwitchToC17 }: Props) {
  const meta = WORKSPACE_TABS.find((t) => t.id === 'opt')!;

  if (lang !== 'c17') {
    return (
      <StagePanel title="Optimized IR" description={meta.description}>
        <StageEmpty title={CMINOR_NO_OPT_MESSAGE}>
          <p className="mb-3">{CMINOR_NO_OPT_DETAIL}</p>
          {onSwitchToC17 ? (
            <button type="button" className="toolbar-btn toolbar-btn-primary" onClick={onSwitchToC17}>
              Switch to Extended C (C17)
            </button>
          ) : null}
        </StageEmpty>
      </StagePanel>
    );
  }

  if (!optimizedIr) {
    return (
      <StagePanel title="Optimized IR" description={meta.description}>
        <StageEmpty title="No optimized IR yet">
          Press <span className="text-accent font-medium">Analyze</span> or{' '}
          <span className="text-accent font-medium">Compile</span> in Extended C mode to dump the optimizer preview.
        </StageEmpty>
      </StagePanel>
    );
  }

  if ('error' in optimizedIr) {
    return (
      <StagePanel title="Optimized IR" description={meta.description}>
        <div className="p-4 text-xs space-y-2">
          <p className="font-semibold text-ink">The optimizer did not produce IR</p>
          <pre className="code-scroll !flex-none max-h-80 border border-line rounded-lg bg-[var(--editor)]">
            {optimizedIr.error}
          </pre>
        </div>
      </StagePanel>
    );
  }

  const { stats } = optimizedIr;
  const pct = shrinkPercent(stats.instructionsBefore, stats.instructionsAfter);
  const after = stripOptHeader(optimizedIr.text);

  return (
    <StagePanel
      title="Optimized IR"
      description={meta.description}
      summary={
        <span className="text-[10px] font-mono text-muted">
          {stats.instructionsBefore ?? '?'} → {stats.instructionsAfter ?? '?'}
          {pct !== null ? ` (−${pct}%)` : ''}
        </span>
      }
      actions={
        <>
          <CopyButton text={after} label="Copy optimized" />
          <DownloadButton text={after} filename="optimized.ir.txt" label="Download" />
        </>
      }
      details={
        <>
          <p>
            This panel shows a <strong className="text-ink font-medium">preview</strong> from{' '}
            <code className="font-mono">--dump-opt-ir</code>. Compile and Run in the Studio still use the unoptimized
            Student IR path — they do not pass <code className="font-mono">--opt</code>.
          </p>
          <p>Instruction counts measure IR size change, not measured runtime speedup.</p>
          <ul className="mt-1 space-y-0.5">
            {stats.passes.map((p) => (
              <li key={p.name}>
                <span className="text-accent font-mono">{passLabel(p.name)}</span>
                <span className="text-muted">
                  {' '}
                  ({p.count}) — {OPT_PASS_HELP[p.name] || 'Student IR optimizer pass.'}
                </span>
              </li>
            ))}
          </ul>
        </>
      }
    >
      <div className="h-full min-h-0 flex flex-col">
        <ul
          className="px-3 py-1.5 border-b border-line text-[11px] flex flex-wrap gap-1.5 shrink-0"
          aria-label="Pass statistics"
        >
          {stats.passes.map((p) => (
            <li
              key={p.name}
              className={`border border-line rounded-md px-1.5 py-0.5 ${p.count > 0 ? 'font-semibold text-ink' : 'text-muted'}`}
              title={OPT_PASS_HELP[p.name] || p.name}
            >
              {passLabel(p.name)}: {p.count}
            </li>
          ))}
          {stats.iterations !== null ? (
            <li className="text-muted self-center ml-auto font-mono">Fixpoint rounds: {stats.iterations}</li>
          ) : null}
        </ul>
        <div className="flex-1 min-h-0 grid grid-cols-1 md:grid-cols-2">
          <div className="min-h-0 flex flex-col md:border-r border-line">
            <div className="px-3 py-1.5 text-[11px] text-muted border-b border-line shrink-0">
              Before — Student IR
            </div>
            <pre className="code-scroll">{studentIr?.text ?? ''}</pre>
          </div>
          <div className="min-h-0 flex flex-col">
            <div className="px-3 py-1.5 text-[11px] text-muted border-b border-line shrink-0">
              After — optimizer dump (preview)
            </div>
            <pre className="code-scroll">{after}</pre>
          </div>
        </div>
      </div>
    </StagePanel>
  );
}
