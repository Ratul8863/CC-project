import { useEffect, useMemo, useState } from 'react';
import {
  Background,
  Controls,
  MarkerType,
  MiniMap,
  ReactFlow,
  useEdgesState,
  useNodesState,
  type Edge,
  type Node,
} from '@xyflow/react';
import '@xyflow/react/dist/style.css';
import type { CompileResult } from '../../types/compiler';
import { StageEmpty, StagePanel } from '../../components/StagePanel';
import { WORKSPACE_TABS } from '../compiler/stageMeta';

const meta = WORKSPACE_TABS.find((t) => t.id === 'cfg')!;

type CfgFn = NonNullable<CompileResult['cfg']>[number];

function blockKind(block: CfgFn['blocks'][number], edges: CfgFn['edges'], isEntry: boolean): string {
  const text = block.instructions.map((i) => i.text).join('\n').toLowerCase();
  if (isEntry) return 'entry';
  if (/\bret\b/.test(text)) return 'return';
  const outs = edges.filter((e) => e.from === block.id);
  if (outs.some((e) => e.kind === 'true' || e.kind === 'false')) return 'conditional';
  if (outs.some((e) => e.fromLabel && e.toLabel && Number(e.to) < Number(e.from))) return 'loop';
  return 'block';
}

function kindStyle(kind: string): { borderLeft: string; background: string } {
  if (kind === 'entry') return { borderLeft: '3px solid var(--accent)', background: 'var(--accent-soft)' };
  if (kind === 'conditional') return { borderLeft: '3px solid var(--warn)', background: 'var(--warn-soft)' };
  if (kind === 'return') return { borderLeft: '3px solid var(--ok)', background: 'var(--ok-soft)' };
  if (kind === 'loop') return { borderLeft: '3px solid var(--err)', background: 'var(--err-soft)' };
  return { borderLeft: '3px solid var(--muted)', background: 'var(--surface)' };
}

function edgeLabel(kind: string): string {
  if (kind === 'true') return 'True';
  if (kind === 'false') return 'False';
  if (kind === 'jmp' || kind === 'jump') return 'Jump';
  return kind;
}

/** Layer nodes by BFS from the first block; fall back to index grid. */
function layoutCfg(selected: CfgFn): { nodes: Node[]; edges: Edge[] } {
  const entryId = selected.blocks[0]?.id;
  const children = new Map<string, string[]>();
  for (const e of selected.edges) {
    if (!children.has(e.from)) children.set(e.from, []);
    if (!children.get(e.from)!.includes(e.to)) children.get(e.from)!.push(e.to);
  }
  const level = new Map<string, number>();
  if (entryId) {
    const q = [entryId];
    level.set(entryId, 0);
    while (q.length) {
      const id = q.shift()!;
      for (const child of children.get(id) || []) {
        if (!level.has(child)) {
          level.set(child, (level.get(id) || 0) + 1);
          q.push(child);
        }
      }
    }
  }
  selected.blocks.forEach((b, i) => {
    if (!level.has(b.id)) level.set(b.id, Math.floor(i / 2) + 1);
  });
  const byLevel = new Map<number, string[]>();
  for (const [id, lv] of level) {
    if (!byLevel.has(lv)) byLevel.set(lv, []);
    byLevel.get(lv)!.push(id);
  }

  const nodes: Node[] = selected.blocks.map((b) => {
    const lv = level.get(b.id) || 0;
    const row = byLevel.get(lv) || [];
    const idx = Math.max(0, row.indexOf(b.id));
    const isEntry = b.id === entryId;
    const kind = blockKind(b, selected.edges, isEntry);
    const style = kindStyle(kind);
    const preview = b.instructions.slice(0, 6).map((ins) => ins.text).join('\n');
    const more = b.instructions.length > 6 ? `\n… +${b.instructions.length - 6} more` : '';
    return {
      id: b.id,
      position: { x: idx * 280, y: lv * 170 },
      data: {
        label: `${b.label}${isEntry ? '  (entry)' : ''}\n${preview}${more}`,
        kind,
        full: b.instructions.map((ins) => ins.text).join('\n'),
      },
      style: {
        whiteSpace: 'pre-wrap',
        fontFamily: 'JetBrains Mono, monospace',
        fontSize: 10,
        width: 240,
        border: '1px solid var(--border)',
        color: 'var(--text)',
        padding: 8,
        borderRadius: 6,
        ...style,
      },
    };
  });

  const edges: Edge[] = selected.edges.map((e, i) => ({
    id: `cfg${i}`,
    source: e.from,
    target: e.to,
    label: edgeLabel(e.kind),
    markerEnd: { type: MarkerType.ArrowClosed, width: 16, height: 16 },
    animated: e.kind === 'true' || e.kind === 'false',
    style: {
      stroke: e.kind === 'true' ? 'var(--ok)' : e.kind === 'false' ? 'var(--err)' : 'var(--muted)',
    },
    labelStyle: { fontSize: 10, fill: 'var(--muted)' },
  }));

  return { nodes, edges };
}

export function CfgViewer({ cfg }: { cfg: CompileResult['cfg'] }) {
  const functions = cfg?.map((c) => c.function) || [];
  const [fn, setFn] = useState(functions[0] || '');
  const [selectedBlock, setSelectedBlock] = useState<string | null>(null);

  useEffect(() => {
    if (functions[0]) setFn(functions[0]);
    setSelectedBlock(null);
  }, [cfg]);

  const graph = useMemo(() => {
    const selected = cfg?.find((c) => c.function === fn);
    if (!selected) return { nodes: [] as Node[], edges: [] as Edge[], detail: null as CfgFn | null };
    const laid = layoutCfg(selected);
    return { ...laid, detail: selected };
  }, [cfg, fn]);

  const [nodes, setNodes, onNodesChange] = useNodesState(graph.nodes);
  const [edges, setEdges, onEdgesChange] = useEdgesState(graph.edges);
  useEffect(() => {
    setNodes(graph.nodes);
    setEdges(graph.edges);
  }, [graph, setNodes, setEdges]);

  const blockText = useMemo(() => {
    if (!selectedBlock || !graph.detail) return null;
    const b = graph.detail.blocks.find((x) => x.id === selectedBlock);
    if (!b) return null;
    return { label: b.label, text: b.instructions.map((i) => i.text).join('\n') || '(empty block)' };
  }, [selectedBlock, graph.detail]);

  return (
    <StagePanel
      title="Control Flow Graph (CFG)"
      description={meta.description}
      details={
        <>
          <p>
            Edges come from Student IR <code className="font-mono">br</code> / <code className="font-mono">jmp</code>{' '}
            destinations. This shows <strong className="text-ink font-medium">possible</strong> paths, not a recorded
            runtime trace.
          </p>
          <div className="flex flex-wrap gap-3 mt-1">
            {[
              ['Entry', 'var(--accent)'],
              ['Conditional', 'var(--warn)'],
              ['Return', 'var(--ok)'],
              ['True edge', 'var(--ok)'],
              ['False edge', 'var(--err)'],
            ].map(([label, color]) => (
              <span key={label} className="inline-flex items-center gap-1.5">
                <span className="legend-dot" style={{ background: color }} />
                {label}
              </span>
            ))}
          </div>
        </>
      }
    >
      {!cfg?.length ? (
        <StageEmpty title="No control-flow graph yet">
          Press <span className="text-accent font-medium">Analyze</span> to build a CFG from Student IR labels and
          branches.
        </StageEmpty>
      ) : (
        <div className="h-full min-h-0 flex flex-col">
          <div className="p-2 border-b border-line text-xs flex flex-wrap gap-2 items-center shrink-0 bg-surface">
            <label className="text-muted" htmlFor="cfg-fn">
              Function
            </label>
            <select
              id="cfg-fn"
              className="select-field"
              value={fn}
              onChange={(e) => {
                setFn(e.target.value);
                setSelectedBlock(null);
              }}
            >
              {functions.map((f) => (
                <option key={f} value={f}>
                  {f}
                </option>
              ))}
            </select>
            <span className="text-muted hidden sm:inline">Click a block to inspect its instructions</span>
          </div>
          <div className="flex-1 min-h-0 grid grid-rows-[1fr_auto] lg:grid-rows-1 lg:grid-cols-[1fr_minmax(14rem,18rem)]">
            <div className="min-h-0 border-b lg:border-b-0 lg:border-r border-line">
              <ReactFlow
                nodes={nodes}
                edges={edges}
                onNodesChange={onNodesChange}
                onEdgesChange={onEdgesChange}
                fitView
                fitViewOptions={{ padding: 0.25 }}
                minZoom={0.25}
                maxZoom={1.6}
                onNodeClick={(_, n) => setSelectedBlock(n.id)}
              >
                <Background gap={18} />
                <Controls showInteractive={false} />
                <MiniMap style={{ width: 96, height: 68 }} pannable zoomable />
              </ReactFlow>
            </div>
            <div className="min-h-[7rem] lg:min-h-0 overflow-auto p-3 text-xs">
              {blockText ? (
                <>
                  <div className="text-[10px] uppercase tracking-wider text-muted mb-1">Block {blockText.label}</div>
                  <pre className="font-mono whitespace-pre-wrap leading-relaxed">{blockText.text}</pre>
                </>
              ) : (
                <p className="text-muted">Select a block to view its full instruction list.</p>
              )}
            </div>
          </div>
        </div>
      )}
    </StagePanel>
  );
}
