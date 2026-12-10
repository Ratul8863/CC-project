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
      position: { x: n.depth * 40, y: Number(n.id.slice(1)) * 56 },
      data: { label: n.label, category: n.category, span: n.span },
      style: {
        border: '1px solid var(--border)',
        background: 'var(--surface)',
        color: 'var(--text)',
        fontSize: 11,
        padding: 6,
        width: 220,
        borderLeft: `3px solid ${
          n.category === 'Function'
            ? 'var(--accent)'
            : n.category === 'Expression'
              ? 'var(--ok)'
              : n.category === 'Statement'
                ? 'var(--warn)'
                : 'var(--muted)'
        }`,
      },
    }));
    // hierarchical y already by index; improve x by depth, spread siblings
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
        leafY += 70;
        placed.set(id, { x: depth * 260, y });
        return y;
      }
      const ys = kids.map((k) => layout(k, depth + 1));
      const y = (Math.min(...ys) + Math.max(...ys)) / 2;
      placed.set(id, { x: depth * 260, y });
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
    }));
    return { nodes, edges };
  }, [ast]);

  const [nodes, setNodes, onNodesChange] = useNodesState(built.nodes);
  const [edges, setEdges, onEdgesChange] = useEdgesState(built.edges);
  useEffect(() => {
    setNodes(built.nodes);
    setEdges(built.edges);
  }, [built, setNodes, setEdges]);

  if (!ast) {
    return <Empty label="No AST — compile or analyze a valid program." />;
  }

  return (
    <div className="h-full grid grid-rows-2 lg:grid-rows-1 lg:grid-cols-2">
      <div className="border-b lg:border-b-0 lg:border-r border-line">
        <ReactFlow
          nodes={nodes}
          edges={edges}
          onNodesChange={onNodesChange}
          onEdgesChange={onEdgesChange}
          fitView
          onNodeClick={(_, n) => {
            const span = (n.data as { span?: { line: number; column: number } | null }).span;
            if (span) onNavigate(span.line, span.column);
          }}
        >
          <Background />
          <Controls />
          <MiniMap />
        </ReactFlow>
      </div>
      <pre className="overflow-auto p-3 text-xs font-mono whitespace-pre-wrap">{ast.text}</pre>
    </div>
  );
}

function Empty({ label }: { label: string }) {
  return <div className="h-full grid place-items-center text-sm text-muted p-6">{label}</div>;
}
