import type { CompileResult } from '../../types/compiler';

export function IrViewer({ studentIr }: { studentIr: CompileResult['studentIr'] }) {
  if (!studentIr) {
    return <div className="h-full grid place-items-center text-sm text-muted">No Student TAC IR yet.</div>;
  }
  return (
    <div className="h-full flex flex-col">
      <div className="px-3 py-2 border-b border-line text-xs text-muted flex justify-between">
        <span>Student Three-Address Code (independent of LLVM IR)</span>
        <button
          type="button"
          className="border border-line px-2 py-0.5 hover:bg-canvas"
          onClick={() => navigator.clipboard.writeText(studentIr.text)}
        >
          Copy
        </button>
      </div>
      <pre className="flex-1 overflow-auto p-3 text-xs font-mono whitespace-pre">{studentIr.text}</pre>
    </div>
  );
}
