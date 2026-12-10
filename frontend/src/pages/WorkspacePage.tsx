import { useEffect, useRef, useState } from 'react';
import { useQuery } from '@tanstack/react-query';
import {
  Download,
  FilePlus,
  FolderOpen,
  Play,
  RefreshCw,
  Save,
  Square,
  CheckCircle2,
  Hammer,
} from 'lucide-react';
import { api } from '../services/api';
import type { CompileResult } from '../types/compiler';
import { SourceEditor } from '../features/editor/SourceEditor';
import { PipelineBar } from '../features/compiler/PipelineBar';
import { TokenViewer } from '../features/tokens/TokenViewer';
import { AstViewer } from '../features/ast/AstViewer';
import { SymbolViewer } from '../features/symbols/SymbolViewer';
import { IrViewer } from '../features/ir/IrViewer';
import { CfgViewer } from '../features/cfg/CfgViewer';
import { CodeArtifactViewer } from '../features/ir/CodeArtifactViewer';
import { DiagnosticsPanel } from '../features/diagnostics/DiagnosticsPanel';
import { useTheme } from '../hooks/useTheme';

const DRAFT_KEY = 'cminor-studio-draft';
const DEFAULT_SOURCE = `int add(int a, int b) {
  return a + b;
}

int main(void) {
  int sum = 0;
  int i;
  for (i = 1; i <= 5; i = i + 1) {
    sum = add(sum, i);
  }
  if (sum != 15) {
    return 1;
  }
  return 0;
}
`;

type Tab = 'tokens' | 'ast' | 'symbols' | 'ir' | 'cfg' | 'llvm' | 'asm' | 'exec';

export function WorkspacePage() {
  const { theme } = useTheme();
  const [source, setSource] = useState(() => localStorage.getItem(DRAFT_KEY) || DEFAULT_SOURCE);
  const [filename, setFilename] = useState('untitled.cm');
  const [tab, setTab] = useState<Tab>('tokens');
  const [result, setResult] = useState<CompileResult | null>(null);
  const [resultHash, setResultHash] = useState<string | null>(null);
  const [busy, setBusy] = useState<'check' | 'analyze' | 'compile' | 'run' | null>(null);
  const [error, setError] = useState<string | null>(null);
  const [cursor, setCursor] = useState({ line: 1, column: 1 });
  const [reveal, setReveal] = useState<{ line: number; column: number } | null>(null);
  const abortRef = useRef<AbortController | null>(null);
  const fileRef = useRef<HTMLInputElement>(null);

  const examplesQ = useQuery({ queryKey: ['examples'], queryFn: () => api.examples() });
  const capsQ = useQuery({ queryKey: ['capabilities'], queryFn: () => api.capabilities() });

  useEffect(() => {
    localStorage.setItem(DRAFT_KEY, source);
  }, [source]);

  const lastSourceRef = useRef(source);
  const [compiledSource, setCompiledSource] = useState<string | null>(null);
  const isStale = Boolean(result && compiledSource !== null && compiledSource !== source);

  const navigate = (line: number, column: number) => {
    setReveal({ line, column });
    setCursor({ line, column });
  };

  const runAction = async (kind: 'check' | 'analyze' | 'compile' | 'run') => {
    abortRef.current?.abort();
    const ac = new AbortController();
    abortRef.current = ac;
    setBusy(kind);
    setError(null);
    try {
      const fn = api[kind];
      const res = await fn(source, ac.signal);
      if (!res.result) throw new Error('Missing result');
      setResult(res.result);
      setResultHash(res.result.sourceHash);
      setCompiledSource(source);
      lastSourceRef.current = source;
      if (kind === 'analyze' || kind === 'compile' || kind === 'run') setTab('tokens');
    } catch (e) {
      if ((e as Error).name === 'AbortError') return;
      setError((e as Error).message || 'Request failed');
    } finally {
      setBusy(null);
    }
  };

  const onOpenFile = async (file: File) => {
    const text = await file.text();
    setSource(text);
    setFilename(file.name);
    setResult(null);
    setCompiledSource(null);
  };

  const downloadSource = () => {
    const blob = new Blob([source], { type: 'text/plain' });
    const url = URL.createObjectURL(blob);
    const a = document.createElement('a');
    a.href = url;
    a.download = filename.endsWith('.cm') || filename.endsWith('.c') ? filename : `${filename}.cm`;
    a.click();
    URL.revokeObjectURL(url);
  };

  const capsFields = (capsQ.data as { capabilities?: { fields?: Record<string, string> } })?.capabilities?.fields;

  return (
    <div className="h-full flex flex-col min-h-0">
      <div className="border-b border-line bg-surface px-2 py-1.5 flex flex-wrap gap-1 items-center text-xs">
        <button type="button" className="toolbar-btn" onClick={() => { setSource(DEFAULT_SOURCE); setFilename('untitled.cm'); setResult(null); }}>
          <FilePlus size={14} /> New
        </button>
        <button type="button" className="toolbar-btn" onClick={() => fileRef.current?.click()}>
          <FolderOpen size={14} /> Open
        </button>
        <input
          ref={fileRef}
          type="file"
          accept=".cm,.c,text/plain"
          className="hidden"
          onChange={(e) => e.target.files?.[0] && onOpenFile(e.target.files[0])}
        />
        <button type="button" className="toolbar-btn" onClick={downloadSource}>
          <Save size={14} /> Save
        </button>
        <select
          className="border border-line bg-canvas px-2 py-1 max-w-[220px]"
          defaultValue=""
          onChange={async (e) => {
            const id = e.target.value;
            if (!id) return;
            const ex = await api.example(id);
            setSource(ex.example.source);
            setFilename(`${id}.cm`);
            setResult(null);
            setCompiledSource(null);
            e.target.value = '';
          }}
        >
          <option value="">Load example…</option>
          {(examplesQ.data?.examples || []).filter((x) => x.available).map((ex) => (
            <option key={ex.id} value={ex.id}>
              {ex.title}
            </option>
          ))}
        </select>
        <div className="w-px h-5 bg-line mx-1" />
        <button type="button" className="toolbar-btn" disabled={!!busy} onClick={() => runAction('check')}>
          <CheckCircle2 size={14} /> Check
        </button>
        <button type="button" className="toolbar-btn" disabled={!!busy} onClick={() => runAction('analyze')}>
          <RefreshCw size={14} /> Analyze
        </button>
        <button type="button" className="toolbar-btn" disabled={!!busy} onClick={() => runAction('compile')}>
          <Hammer size={14} /> Compile
        </button>
        <button type="button" className="toolbar-btn" disabled={!!busy} onClick={() => runAction('run')}>
          <Play size={14} /> Run
        </button>
        <button
          type="button"
          className="toolbar-btn"
          disabled={!busy}
          onClick={() => abortRef.current?.abort()}
        >
          <Square size={14} /> Stop
        </button>
        <button
          type="button"
          className="toolbar-btn"
          disabled={!result?.jobId}
          onClick={() => {
            if (!result) return;
            for (const t of ['assembly', 'llvm_ir', 'source'] as const) {
              window.open(api.artifactUrl(result.jobId, t), '_blank');
            }
          }}
        >
          <Download size={14} /> Artifacts
        </button>
        {busy && <span className="text-muted ml-2">{busy}…</span>}
        {isStale && <span className="text-[color:var(--warn)] ml-2">Results stale — source changed</span>}
        {error && <span className="text-[color:var(--err)] ml-2">{error}</span>}
      </div>

      <PipelineBar
        stages={result?.stages}
        onSelect={(t) => {
          if (t === 'source') return;
          setTab(t as Tab);
        }}
      />

      <div className="flex-1 min-h-0 grid grid-cols-1 lg:grid-cols-2">
        <section className="min-h-[280px] border-b lg:border-b-0 lg:border-r border-line flex flex-col">
          <div className="px-3 py-1 border-b border-line text-xs text-muted flex justify-between bg-surface">
            <span>{filename}</span>
            <span>C Minor</span>
          </div>
          <div className="flex-1 min-h-0">
            <SourceEditor
              value={source}
              onChange={(v) => setSource(v)}
              diagnostics={isStale ? [] : result?.diagnostics || []}
              theme={theme}
              reveal={reveal}
            />
          </div>
        </section>

        <section className="min-h-[280px] flex flex-col min-h-0">
          <div className="flex gap-1 px-2 py-1 border-b border-line bg-surface text-xs overflow-x-auto">
            {(
              [
                ['tokens', 'Tokens'],
                ['ast', 'AST'],
                ['symbols', 'Symbols'],
                ['ir', 'Student IR'],
                ['cfg', 'CFG'],
                ['llvm', 'LLVM IR'],
                ['asm', 'Assembly'],
                ['exec', 'Execution'],
              ] as const
            ).map(([id, label]) => (
              <button
                key={id}
                type="button"
                className={`px-2 py-1 border ${tab === id ? 'border-accent text-accent' : 'border-transparent text-muted'}`}
                onClick={() => setTab(id)}
              >
                {label}
              </button>
            ))}
          </div>
          <div className="flex-1 min-h-0 bg-canvas">
            {tab === 'tokens' && (
              <TokenViewer tokens={isStale ? [] : result?.tokens || []} onNavigate={navigate} />
            )}
            {tab === 'ast' && <AstViewer ast={isStale ? null : result?.ast || null} onNavigate={navigate} />}
            {tab === 'symbols' && (
              <SymbolViewer symbols={isStale ? [] : result?.symbols || []} onNavigate={navigate} />
            )}
            {tab === 'ir' && <IrViewer studentIr={isStale ? null : result?.studentIr || null} />}
            {tab === 'cfg' && <CfgViewer cfg={isStale ? [] : result?.cfg || []} />}
            {tab === 'llvm' && (
              <CodeArtifactViewer title="LLVM IR" code={isStale ? null : result?.llvmIr} filename="output.ll" />
            )}
            {tab === 'asm' && (
              <CodeArtifactViewer title="x86-64 Assembly" code={isStale ? null : result?.assembly} filename="output.s" />
            )}
            {tab === 'exec' && (
              <div className="p-4 text-sm space-y-2">
                <div>Compilation status: {result?.status || '—'}</div>
                <div>Object: {result?.stages.object?.status || '—'}</div>
                <div>Executable: {result?.stages.executable?.status || '—'}</div>
                <div>Run: {result?.stages.run?.status || '—'}</div>
                <div>Runtime exit: {result?.runtimeExit ?? '—'}</div>
                <p className="text-muted text-xs">
                  Compiler success is independent of the program exit status. C Minor has no I/O builtins.
                </p>
              </div>
            )}
          </div>
        </section>
      </div>

      <div className="h-40 border-t border-line shrink-0">
        <DiagnosticsPanel
          diagnostics={isStale ? [] : result?.diagnostics || []}
          result={isStale ? null : result}
          onNavigate={navigate}
        />
      </div>

      <footer className="h-7 border-t border-line bg-surface px-3 text-[11px] text-muted flex items-center gap-4 shrink-0">
        <span>language: C Minor</span>
        <span>backend: {capsFields?.backends || result?.backend || 'llvm'}</span>
        <span>target: {capsFields?.target || result?.target || 'x86_64-pc-linux-gnu'}</span>
        <span>
          Ln {cursor.line}, Col {cursor.column}
        </span>
        <span className="ml-auto">job: {result?.jobId ? result.jobId.slice(0, 8) : '—'} {busy || result?.status || 'idle'}</span>
      </footer>

      <style>{`
        .toolbar-btn {
          display: inline-flex;
          align-items: center;
          gap: 0.35rem;
          border: 1px solid var(--border);
          padding: 0.25rem 0.5rem;
          background: var(--canvas);
        }
        .toolbar-btn:disabled { opacity: 0.5; }
        .toolbar-btn:hover:not(:disabled) { background: var(--surface); }
      `}</style>
    </div>
  );
}
