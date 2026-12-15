import { useState, type ReactNode } from 'react';
import { ChevronDown, ChevronRight, ClipboardCopy, Download } from 'lucide-react';

export function StagePanel({
  title,
  description,
  summary,
  actions,
  details,
  empty,
  children,
}: {
  title: string;
  description: string;
  summary?: ReactNode;
  actions?: ReactNode;
  /** Progressive disclosure for technical notes. */
  details?: ReactNode;
  empty?: boolean;
  children: ReactNode;
}) {
  const [open, setOpen] = useState(false);

  return (
    <div className="h-full min-h-0 flex flex-col">
      <div className="stage-panel-head">
        <div className="min-w-0 flex-1">
          <div className="flex items-center gap-2 flex-wrap">
            <h2 className="text-sm font-semibold text-ink leading-none">{title}</h2>
            {summary}
          </div>
          <p className="text-xs text-muted mt-1.5 leading-relaxed max-w-3xl">{description}</p>
        </div>
        {actions ? <div className="flex items-center gap-1.5 shrink-0 flex-wrap justify-end">{actions}</div> : null}
      </div>
      {details ? (
        <div className="border-b border-line bg-[var(--surface)]">
          <button
            type="button"
            className="w-full px-3 py-1.5 text-[11px] text-muted hover:text-ink hover:bg-[var(--surface-2)] transition flex items-center gap-1.5 text-left"
            onClick={() => setOpen((v) => !v)}
            aria-expanded={open}
          >
            {open ? <ChevronDown size={13} /> : <ChevronRight size={13} />}
            Technical details
          </button>
          {open ? <div className="px-3 pb-2.5 text-[11px] text-muted leading-relaxed space-y-1">{details}</div> : null}
        </div>
      ) : null}
      <div className={`flex-1 min-h-0 ${empty ? '' : ''}`}>{children}</div>
    </div>
  );
}

export function StageEmpty({
  title,
  children,
}: {
  title: string;
  children: ReactNode;
}) {
  return (
    <div className="empty-state">
      <div className="empty-state-card">
        <div className="text-ink font-semibold mb-1">{title}</div>
        <div className="text-xs leading-relaxed">{children}</div>
      </div>
    </div>
  );
}

export function CopyButton({
  text,
  label = 'Copy',
  disabled,
}: {
  text: string;
  label?: string;
  disabled?: boolean;
}) {
  const [copied, setCopied] = useState(false);
  return (
    <button
      type="button"
      className="toolbar-btn !py-1 !px-2"
      disabled={disabled || !text}
      title={label}
      onClick={async () => {
        await navigator.clipboard.writeText(text);
        setCopied(true);
        window.setTimeout(() => setCopied(false), 1500);
      }}
    >
      <ClipboardCopy size={13} />
      {copied ? 'Copied' : label}
    </button>
  );
}

export function DownloadButton({
  text,
  filename,
  label = 'Download',
}: {
  text: string;
  filename: string;
  label?: string;
}) {
  return (
    <a
      className="toolbar-btn !py-1 !px-2 no-underline"
      href={`data:text/plain;charset=utf-8,${encodeURIComponent(text)}`}
      download={filename}
      title={label}
    >
      <Download size={13} />
      {label}
    </a>
  );
}
