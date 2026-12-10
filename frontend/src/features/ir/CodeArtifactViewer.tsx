export function CodeArtifactViewer({
  title,
  code,
  filename,
}: {
  title: string;
  code: string | null | undefined;
  filename: string;
}) {
  if (!code) {
    return <div className="h-full grid place-items-center text-sm text-muted">No {title} available yet.</div>;
  }
  return (
    <div className="h-full flex flex-col">
      <div className="px-3 py-2 border-b border-line text-xs flex gap-2 items-center">
        <span className="text-muted flex-1">{title}</span>
        <button
          type="button"
          className="border border-line px-2 py-0.5 hover:bg-canvas"
          onClick={() => navigator.clipboard.writeText(code)}
        >
          Copy
        </button>
        <a
          className="border border-line px-2 py-0.5 hover:bg-canvas"
          href={`data:text/plain;charset=utf-8,${encodeURIComponent(code)}`}
          download={filename}
        >
          Download
        </a>
      </div>
      <pre className="flex-1 overflow-auto p-3 text-xs font-mono whitespace-pre">{code}</pre>
    </div>
  );
}
