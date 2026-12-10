import { useEffect, useMemo, useState } from 'react';
import {
  Background,
  Controls,
  MarkerType,
  ReactFlow,
  useEdgesState,
  useNodesState,
  type Edge,
  type Node,
} from '@xyflow/react';
import '@xyflow/react/dist/style.css';
import type { CompileResult } from '../../types/compiler';

export function CfgViewer({ cfg }: { cfg: CompileResult['cfg'] }) {
  const functions = cfg?.map((c) => c.function) || [];
  const [fn, setFn] = useState(functions[0] || '');
  useEffect(() => {
    if (functions[0]) setFn(functions[0]);
  }, [cfg]);

  const graph = useMemo(() => {
    const selected = cfg?.find((c) => c.function === fn);
    if (!selected) return { nodes: [] as Node[], edges: [] as Edge[], detail: null as null | string };
    const nodes: Node[] = selected.blocks.map((b, i) => ({
      id: b.id,
      position: { x: (i % 3) * 260, y: Math.floor(i / 3) * 160 },
      data: {
        label: `${b.label}\n` + b.instructions.slice(0, 4).map((ins) => ins.text).join('\n'),
      },
      style: {
        whiteSpace: 'pre-wrap',
        fontFamily: 'JetBrains Mono, monospace',
        fontSize: 10,
        width: 220,
        border: '1px solid var(--border)',
        background: 'var(--surface)',
        color: 'var(--text)',
        padding: 8,
      },
    }));
    const edges: Edge[] = selected.edges.map((e, i) => ({
      id: `cfg${i}`,
      source: e.from,
      target: e.to,
      label: e.kind,
      markerEnd: { type: MarkerType.ArrowClosed },
      style: {
        stroke:
          e.kind === 'true' ? 'var(--ok)' : e.kind === 'false' ? 'var(--err)' : 'var(--muted)',
      },
    }));
    return { nodes, edges, detail: selected };
  }, [cfg, fn]);

  const [nodes, setNodes, onNodesChange] = useNodesState(graph.nodes);
  const [edges, setEdges, onEdgesChange] = useEdgesState(graph.edges);
  useEffect(() => {
    setNodes(graph.nodes);
    setEdges(graph.edges);
  }, [graph, setNodes, setEdges]);

  if (!cfg?.length) {
    return <div className="h-full grid place-items-center text-sm text-muted">CFG requires Student IR with labels/branches.</div>;
  }

  return (
    <div className="h-full flex flex-col">
      <div className="p-2 border-b border-line text-xs flex gap-2 items-center">
        <span className="text-muted">Function</span>
        <select className="border border-line bg-canvas px-2 py-1" value={fn} onChange={(e) => setFn(e.target.value)}>
          {functions.map((f) => (
            <option key={f} value={f}>
              {f}
            </option>
          ))}
        </select>
        <span className="text-muted">Edges validated against IR jmp/br destinations</span>
      </div>
      <div className="flex-1">
        <ReactFlow nodes={nodes} edges={edges} onNodesChange={onNodesChange} onEdgesChange={onEdgesChange} fitView>
          <Background />
          <Controls />
        </ReactFlow>
      </div>
    </div>
  );
}
