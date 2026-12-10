import { useCallback, useEffect, useRef, useState } from 'react';

type Orientation = 'horizontal' | 'vertical';

function clamp(n: number, min: number, max: number) {
  return Math.min(max, Math.max(min, n));
}

export function SplitPane({
  orientation,
  initial = 50,
  min = 20,
  max = 80,
  storageKey,
  className = '',
  children,
}: {
  orientation: Orientation;
  /** First pane size in percent (0–100). */
  initial?: number;
  min?: number;
  max?: number;
  storageKey?: string;
  className?: string;
  children: React.ReactNode[];
}) {
  const left = children[0];
  const right = children[1];
  const [firstPct, setFirstPct] = useState(() => {
    if (storageKey) {
      const raw = localStorage.getItem(storageKey);
      const n = raw != null ? Number(raw) : NaN;
      if (Number.isFinite(n)) return clamp(n, min, max);
    }
    return clamp(initial, min, max);
  });
  const [dragging, setDragging] = useState(false);
  const rootRef = useRef<HTMLDivElement>(null);

  useEffect(() => {
    if (storageKey) localStorage.setItem(storageKey, String(firstPct));
  }, [firstPct, storageKey]);

  const onPointerDown = useCallback(
    (e: React.PointerEvent<HTMLDivElement>) => {
      e.preventDefault();
      const el = e.currentTarget;
      el.setPointerCapture(e.pointerId);
      setDragging(true);

      const move = (ev: PointerEvent) => {
        const root = rootRef.current;
        if (!root) return;
        const rect = root.getBoundingClientRect();
        if (orientation === 'horizontal') {
          const pct = ((ev.clientX - rect.left) / rect.width) * 100;
          setFirstPct(clamp(pct, min, max));
        } else {
          const pct = ((ev.clientY - rect.top) / rect.height) * 100;
          setFirstPct(clamp(pct, min, max));
        }
      };

      const up = (ev: PointerEvent) => {
        el.releasePointerCapture(ev.pointerId);
        setDragging(false);
        window.removeEventListener('pointermove', move);
        window.removeEventListener('pointerup', up);
        window.removeEventListener('pointercancel', up);
      };

      window.addEventListener('pointermove', move);
      window.addEventListener('pointerup', up);
      window.addEventListener('pointercancel', up);
    },
    [orientation, min, max],
  );

  const isH = orientation === 'horizontal';
  const gridStyle: React.CSSProperties = isH
    ? {
        gridTemplateColumns: `minmax(0, ${firstPct}%) 6px minmax(0, ${100 - firstPct}%)`,
        gridTemplateRows: 'minmax(0, 1fr)',
      }
    : {
        gridTemplateRows: `minmax(0, ${firstPct}%) 6px minmax(0, ${100 - firstPct}%)`,
        gridTemplateColumns: 'minmax(0, 1fr)',
      };

  return (
    <div
      ref={rootRef}
      className={`h-full min-h-0 grid ${className}`}
      style={gridStyle}
    >
      <div className="min-h-0 min-w-0 overflow-hidden flex flex-col">{left}</div>
      <div
        role="separator"
        aria-orientation={orientation}
        aria-valuenow={Math.round(firstPct)}
        tabIndex={0}
        onPointerDown={onPointerDown}
        onKeyDown={(e) => {
          const step = e.shiftKey ? 5 : 2;
          if (isH) {
            if (e.key === 'ArrowLeft') setFirstPct((p) => clamp(p - step, min, max));
            if (e.key === 'ArrowRight') setFirstPct((p) => clamp(p + step, min, max));
          } else {
            if (e.key === 'ArrowUp') setFirstPct((p) => clamp(p - step, min, max));
            if (e.key === 'ArrowDown') setFirstPct((p) => clamp(p + step, min, max));
          }
        }}
        className={`relative z-10 group select-none touch-none ${
          isH ? 'cursor-col-resize' : 'cursor-row-resize'
        } ${dragging ? 'bg-[var(--accent-soft)]' : 'bg-transparent hover:bg-[var(--accent-soft)]'}`}
        title="Drag to resize"
      >
        <div
          className={`absolute left-1/2 top-1/2 -translate-x-1/2 -translate-y-1/2 rounded-full bg-[var(--border-strong)] group-hover:bg-accent transition ${
            isH ? 'w-1 h-8' : 'h-1 w-8'
          } ${dragging ? '!bg-accent' : ''}`}
        />
      </div>
      <div className="min-h-0 min-w-0 overflow-hidden flex flex-col">{right}</div>
      {dragging && <div className="fixed inset-0 z-40" style={{ cursor: isH ? 'col-resize' : 'row-resize' }} />}
    </div>
  );
}
