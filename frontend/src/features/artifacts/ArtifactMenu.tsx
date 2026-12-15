import { useEffect, useRef, useState } from 'react';
import { Download } from 'lucide-react';
import type { ArtifactLink } from '../../utils/artifacts';

/** Toolbar dropdown: one ordinary download link per artifact. */
export function ArtifactMenu({ links }: { links: ArtifactLink[] }) {
  const [open, setOpen] = useState(false);
  const ref = useRef<HTMLDivElement | null>(null);

  useEffect(() => {
    if (!open) return;
    const onDown = (e: MouseEvent) => {
      if (ref.current && !ref.current.contains(e.target as Node)) setOpen(false);
    };
    const onKey = (e: KeyboardEvent) => {
      if (e.key === 'Escape') setOpen(false);
    };
    document.addEventListener('mousedown', onDown);
    document.addEventListener('keydown', onKey);
    return () => {
      document.removeEventListener('mousedown', onDown);
      document.removeEventListener('keydown', onKey);
    };
  }, [open]);

  return (
    <div className="relative" ref={ref}>
      <button
        type="button"
        className="toolbar-btn"
        disabled={links.length === 0}
        title={
          links.length === 0
            ? 'Compile or Run first to download LLVM IR, assembly, and other artifacts'
            : 'Download compiler artifacts from the last job'
        }
        aria-haspopup="menu"
        aria-expanded={open}
        onClick={() => setOpen((o) => !o)}
      >
        <Download size={14} />
        <span className="hidden md:inline">Artifacts</span>
      </button>
      {open && links.length > 0 && (
        <div
          role="menu"
          className="absolute right-0 z-30 mt-1 min-w-[190px] rounded-md border border-[var(--border)] bg-[var(--surface)] p-1 shadow-lg"
        >
          {links.map((l) => (
            <a
              key={l.type}
              role="menuitem"
              href={l.href}
              download={l.filename}
              className="flex items-center justify-between gap-3 rounded px-2 py-1.5 text-xs hover:bg-[var(--surface-2)]"
              onClick={() => setOpen(false)}
            >
              <span>{l.label}</span>
              <span className="font-mono text-[10px] opacity-60">{l.filename}</span>
            </a>
          ))}
        </div>
      )}
    </div>
  );
}
