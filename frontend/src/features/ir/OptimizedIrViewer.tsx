import type { CompileResult } from '../../types/compiler';
import { CMINOR_NO_OPT_MESSAGE, passLabel, shrinkPercent, stripOptHeader } from '../../utils/optIr';

interface Props {
  lang: 'cminor' | 'c17';
  studentIr: CompileResult['studentIr'];
  optimizedIr: CompileResult['optimizedIr'];
}

/** Before/after view of the Extended C student IR optimiser (`--dump-opt-ir`). */
export function OptimizedIrViewer({ lang, studentIr, optimizedIr }: Props) {
  if (lang !== 'c17') {
    return (
      <div className="h-full grid place-items-center text-sm text-muted p-4 text-center">
        <div>
          <p>{CMINOR_NO_OPT_MESSAGE}</p>
          <p className="text-xs mt-1">Switch to Extended C (C17) mode to see the student IR optimiser.</p>
        </div>
      </div>
    );
  }
  if (!optimizedIr) {
    return (
      <div className="h-full grid place-items-center text-sm text-muted">
        No optimized IR yet. Analyze or compile the program.
      </div>
    );
  }
  if ('error' in optimizedIr) {
    return (
      <div className="h-full p-3 text-xs">
        <p className="font-semibold mb-1">The optimizer did not produce IR</p>
        <pre className="whitespace-pre-wrap font-mono">{optimizedIr.error}</pre>
      </div>
    );
  }
  const { stats } = optimizedIr;
  const pct = shrinkPercent(stats.instructionsBefore, stats.instructionsAfter);
  const after = stripOptHeader(optimizedIr.text);
  return (
    <div className="h-full flex flex-col">
      <div className="px-3 py-2 border-b border-line text-xs flex flex-wrap gap-x-3 gap-y-1 items-center">
        <span className="font-semibold">
          Instructions: {stats.instructionsBefore ?? '?'} → {stats.instructionsAfter ?? '?'}
          {pct !== null ? ` (−${pct}%)` : ''}
        </span>
        {stats.iterations !== null && <span className="text-muted">fixpoint rounds: {stats.iterations}</span>}
        <button
          type="button"
          className="ml-auto border border-line px-2 py-0.5 hover:bg-canvas"
          onClick={() => navigator.clipboard.writeText(after)}
        >
          Copy optimized IR
        </button>
      </div>
      <ul className="px-3 py-1.5 border-b border-line text-[11px] flex flex-wrap gap-1.5" aria-label="Pass statistics">
        {stats.passes.map((p) => (
          <li
            key={p.name}
            className={`border border-line px-1.5 py-0.5 ${p.count > 0 ? 'font-semibold' : 'text-muted'}`}
            title={p.name}
          >
            {passLabel(p.name)}: {p.count}
          </li>
        ))}
      </ul>
      <div className="flex-1 min-h-0 grid grid-cols-1 md:grid-cols-2">
        <div className="min-h-0 flex flex-col md:border-r border-line">
          <div className="px-3 py-1 text-[11px] uppercase tracking-wide text-muted border-b border-line">
            Before (Student IR)
          </div>
          <pre className="flex-1 overflow-auto p-3 text-xs font-mono whitespace-pre">{studentIr?.text ?? ''}</pre>
        </div>
        <div className="min-h-0 flex flex-col">
          <div className="px-3 py-1 text-[11px] uppercase tracking-wide text-muted border-b border-line">
            After (--opt)
          </div>
          <pre className="flex-1 overflow-auto p-3 text-xs font-mono whitespace-pre">{after}</pre>
        </div>
      </div>
    </div>
  );
}
