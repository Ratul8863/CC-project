import { useEffect, useMemo } from 'react';
import {
  Background,
  Controls,
  MiniMap,
  ReactFlow,
  useEdgesState,
  useNodesState,
  type Edge,
  type Node,
} from '@xyflow/react';
import '@xyflow/react/dist/style.css';
import type { CompileResult } from '../../types/compiler';
import { CopyButton, DownloadButton, StageEmpty, StagePanel } from '../../components/StagePanel';
import { WORKSPACE_TABS } from '../compiler/stageMeta';

const meta = WORKSPACE_TABS.find((t) => t.id === 'ast')!;

function categoryColor(category: string): string {
  if (category === 'Function') return 'var(--accent)';
  if (category === 'Expression') return 'var(--ok)';
  if (category === 'Statement') return 'var(--warn)';
  return 'var(--muted)';
}

export function AstViewer({
  ast,
  onNavigate,
}: {
  ast: CompileResult['ast'];
  onNavigate: (line: number, column: number) => void;
}) {
  const built = useMemo(() => {
    if (!ast) return { nodes: [] as Node[], edges: [] as Edge[] };
    const nodes: Node[] = ast.nodes.map((n) => ({
      id: n.id,
      position: { x: 0, y: 0 },
      data: { label: n.label, category: n.category, span: n.span },
      style: {
        border: '1px solid var(--border)',
        background: 'var(--surface)',
        color: 'var(--text)',
        fontSize: 11,
        padding: 6,
        width: 220,
        borderRadius: 6,
        borderLeft: `3px solid ${categoryColor(n.category)}`,
      },
    }));
    const children = new Map<string, string[]>();
    for (const e of ast.edges) {
      if (!children.has(e.parent)) children.set(e.parent, []);
      children.get(e.parent)!.push(e.child);
    }
    const placed = new Map<string, { x: number; y: number }>();
    let leafY = 0;
    const layout = (id: string, depth: number): number => {
      const kids = children.get(id) || [];
      if (!kids.length) {
        const y = leafY;
        leafY += 76;
        placed.set(id, { x: depth * 270, y });
        return y;
      }
      const ys = kids.map((k) => layout(k, depth + 1));
      const y = (Math.min(...ys) + Math.max(...ys)) / 2;
      placed.set(id, { x: depth * 270, y });
      return y;
    };
    if (ast.rootId) layout(ast.rootId, 0);
    for (const n of nodes) {
      const p = placed.get(n.id);
      if (p) n.position = p;
    }
    const edges: Edge[] = ast.edges.map((e, i) => ({
      id: `e${i}`,
      source: e.parent,
      target: e.child,
      style: { stroke: 'var(--muted)' },
      type: 'smoothstep',
    }));
    return { nodes, edges };
  }, [ast]);

  const [nodes, setNodes, onNodesChange] = useNodesState(built.nodes);
  const [edges, setEdges, onEdgesChange] = useEdgesState(built.edges);
  useEffect(() => {
    setNodes(built.nodes);
    setEdges(built.edges);
  }, [built, setNodes, setEdges]);

  return (
    <StagePanel
      title="Abstract Syntax Tree (AST)"
      description={meta.description}
      actions={
        ast ? (
          <>
            <CopyButton text={ast.text} label="Copy tree" />
            <DownloadButton text={ast.text} filename="ast.txt" />
          </>
        ) : null
      }
      details={
        <>
          <p>
            The AST shows <strong className="text-ink font-medium">code structure</strong>, not runtime execution order.
            Click a graph node to jump to its source location.
          </p>
          <div className="flex flex-wrap gap-3 mt-1">
            {[
              ['Function', 'var(--accent)'],
              ['Statement', 'var(--warn)'],
              ['Expression', 'var(--ok)'],
              ['Other', 'var(--muted)'],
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
      {!ast ? (
        <StageEmpty title="No AST yet">
          Press <span className="text-accent font-medium">Analyze</span> on a valid program to build the syntax tree.
        </StageEmpty>
      ) : (
        <div className="h-full min-h-0 grid grid-rows-2 lg:grid-rows-1 lg:grid-cols-2">
          <div className="border-b lg:border-b-0 lg:border-r border-line min-h-0 relative">
            <div className="absolute top-2 left-2 z-10 text-[10px] uppercase tracking-wider text-muted bg-surface/90 border border-line rounded px-1.5 py-0.5">
              Graph
            </div>
            <ReactFlow
              nodes={nodes}
              edges={edges}
              onNodesChange={onNodesChange}
              onEdgesChange={onEdgesChange}
              fitView
              fitViewOptions={{ padding: 0.2 }}
              minZoom={0.2}
              maxZoom={1.5}
              onNodeClick={(_, n) => {
                const span = (n.data as { span?: { line: number; column: number } | null }).span;
                if (span) onNavigate(span.line, span.column);
              }}
            >
              <Background gap={18} />
              <Controls showInteractive={false} />
              <MiniMap
                pannable
                zoomable
                style={{ width: 100, height: 72 }}
                maskColor="color-mix(in srgb, var(--bg) 55%, transparent)"
              />
            </ReactFlow>
          </div>
          <div className="min-h-0 flex flex-col">
            <div className="px-3 py-1.5 text-[10px] uppercase tracking-wider text-muted border-b border-line shrink-0">
              Textual tree
            </div>
            <pre className="code-scroll whitespace-pre-wrap">{ast.text}</pre>
          </div>
        </div>
      )}
    </StagePanel>
  );
}
