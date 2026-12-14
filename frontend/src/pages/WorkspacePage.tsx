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
  Code2,
  PanelsTopLeft,
  Sparkles,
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
import { ExecutionPanel } from '../features/execution/ExecutionPanel';
import { SplitPane } from '../components/SplitPane';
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
type MobilePane = 'editor' | 'output';

export function WorkspacePage() {
  const { theme } = useTheme();
  const [source, setSource] = useState(() => localStorage.getItem(DRAFT_KEY) || DEFAULT_SOURCE);
  const [filename, setFilename] = useState('untitled.cm');
  const [tab, setTab] = useState<Tab>('tokens');
  const [result, setResult] = useState<CompileResult | null>(null);
  const [busy, setBusy] = useState<'check' | 'analyze' | 'compile' | 'run' | null>(null);
  const [error, setError] = useState<string | null>(null);
  const [cursor, setCursor] = useState({ line: 1, column: 1 });
  const [reveal, setReveal] = useState<{ line: number; column: number } | null>(null);
  const [mobilePane, setMobilePane] = useState<MobilePane>('editor');
  const [diagOpen, setDiagOpen] = useState(true);
  const [clientCancelled, setClientCancelled] = useState(false);
  const abortRef = useRef<AbortController | null>(null);
  const fileRef = useRef<HTMLInputElement>(null);

  const examplesQ = useQuery({ queryKey: ['examples'], queryFn: () => api.examples() });
  const capsQ = useQuery({ queryKey: ['capabilities'], queryFn: () => api.capabilities() });

  useEffect(() => {
    localStorage.setItem(DRAFT_KEY, source);
  }, [source]);

  const [compiledSource, setCompiledSource] = useState<string | null>(null);
  const isStale = Boolean(result && compiledSource !== null && compiledSource !== source);

  const navigate = (line: number, column: number) => {
    setReveal({ line, column });
    setCursor({ line, column });
    setMobilePane('editor');
  };

  const runAction = async (kind: 'check' | 'analyze' | 'compile' | 'run') => {
    abortRef.current?.abort();
    const ac = new AbortController();
    abortRef.current = ac;
    setBusy(kind);
    setError(null);
    setClientCancelled(false);
    try {
      const fn = api[kind];
      const res = await fn(source, ac.signal);
      if (!res.result) throw new Error('Missing result');
      setResult(res.result);
      setCompiledSource(source);
      setDiagOpen(true);
      setMobilePane('output');
      if (kind === 'check') {
        // Diagnostics are the primary Check view.
      } else if (kind === 'analyze') {
        setTab('tokens');
      } else if (kind === 'compile') {
        const failed =
          res.result.status === 'compile_error' || res.result.status === 'link_error';
        setTab(failed ? 'exec' : res.result.llvmIr ? 'llvm' : 'asm');
      } else if (kind === 'run') {
        setTab('exec');
      }
    } catch (e) {
      if ((e as Error).name === 'AbortError') {
        // Abort closes the HTTP request; backend kills only this job's tracked processes.
        setClientCancelled(true);
        if (kind === 'run' || kind === 'compile') {
          setTab('exec');
          setMobilePane('output');
        }
        return;
      }
      setError((e as Error).message || 'Request failed');
      if (kind === 'run' || kind === 'compile') {
        setTab('exec');
        setMobilePane('output');
      }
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
  const tabs = [
    ['tokens', 'Tokens'],
    ['ast', 'AST'],
    ['symbols', 'Symbols'],
    ['ir', 'Student IR'],
    ['cfg', 'CFG'],
    ['llvm', 'LLVM IR'],
    ['asm', 'Assembly'],
    ['exec', 'Execution'],
  ] as const;

  const editorPanel = (
    <section key="editor" className="ide-panel h-full">
      <div className="ide-panel-head">
        <div className="flex items-center gap-2 min-w-0">
          <span className="w-2 h-2 rounded-full bg-accent shrink-0" />
          <span className="text-xs font-semibold truncate">{filename}</span>
        </div>
        <span className="text-[10px] uppercase tracking-[0.14em] text-muted font-semibold">Source</span>
      </div>
      <div className="flex-1 min-h-0 bg-[var(--editor)]">
        <SourceEditor
          value={source}
          onChange={setSource}
          diagnostics={isStale ? [] : result?.diagnostics || []}
          theme={theme}
          reveal={reveal}
        />
      </div>
    </section>
  );

  const outputPanel = (
    <section key="output" className="ide-panel h-full">
      <div className="ide-panel-head !py-1.5">
        <div className="flex gap-1 overflow-x-auto w-full pr-1">
          {tabs.map(([id, label]) => (
            <button
              key={id}
              type="button"
              className={`tab-chip ${tab === id ? 'tab-chip-active' : ''}`}
              onClick={() => setTab(id)}
            >
              {label}
            </button>
          ))}
        </div>
      </div>
      <div className="flex-1 min-h-0 bg-[var(--surface-2)]">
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
          <CodeArtifactViewer
            title="x86-64 Assembly"
            code={isStale ? null : result?.assembly}
            filename="output.s"
          />
        )}
        {tab === 'exec' && (
          <ExecutionPanel
            result={result}
            busy={busy}
            networkError={error}
            isStale={isStale}
            clientCancelled={clientCancelled}
            runTimeoutMs={5000}
          />
        )}
      </div>
    </section>
  );

  return (
    <div className="h-full flex flex-col min-h-0">
      <div className="px-2 sm:px-3 pt-2 sm:pt-3">
        <div className="rounded-[var(--radius)] border border-line bg-surface/95 shadow-panel p-2 sm:p-2.5 space-y-2">
          <div className="flex flex-wrap items-center gap-1.5">
            <button
              type="button"
              className="toolbar-btn"
              onClick={() => {
                setSource(DEFAULT_SOURCE);
                setFilename('untitled.cm');
                setResult(null);
              }}
            >
              <FilePlus size={14} />
              <span className="hidden sm:inline">New</span>
            </button>
            <button type="button" className="toolbar-btn" onClick={() => fileRef.current?.click()}>
              <FolderOpen size={14} />
              <span className="hidden sm:inline">Open</span>
            </button>
            <input
              ref={fileRef}
              type="file"
              accept=".cm,.c,text/plain"
              className="hidden"
              onChange={(e) => e.target.files?.[0] && onOpenFile(e.target.files[0])}
            />
            <button type="button" className="toolbar-btn" onClick={downloadSource}>
              <Save size={14} />
              <span className="hidden sm:inline">Save</span>
            </button>
            <select
              className="select-field max-w-[10rem] sm:max-w-[15rem]"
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
              {(examplesQ.data?.examples || [])
                .filter((x) => x.available)
                .map((ex) => (
                  <option key={ex.id} value={ex.id}>
                    {ex.title}
                  </option>
                ))}
            </select>

            <div className="hidden sm:block w-px h-5 bg-line mx-1" />

            <button type="button" className="toolbar-btn" disabled={!!busy} onClick={() => runAction('check')}>
              <CheckCircle2 size={14} />
              <span className="hidden sm:inline">Check</span>
            </button>
            <button
              type="button"
              className="toolbar-btn toolbar-btn-primary"
              disabled={!!busy}
              onClick={() => runAction('analyze')}
            >
              <RefreshCw size={14} className={busy === 'analyze' ? 'animate-spin' : ''} />
              Analyze
            </button>
            <button type="button" className="toolbar-btn" disabled={!!busy} onClick={() => runAction('compile')}>
              <Hammer size={14} />
              <span className="hidden sm:inline">Compile</span>
            </button>
            <button type="button" className="toolbar-btn toolbar-btn-run" disabled={!!busy} onClick={() => runAction('run')}>
              <Play size={14} />
              Run
            </button>
            <button type="button" className="toolbar-btn" disabled={!busy} onClick={() => abortRef.current?.abort()}>
              <Square size={14} />
              <span className="hidden md:inline">Stop</span>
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
              <Download size={14} />
              <span className="hidden md:inline">Artifacts</span>
            </button>

            <div className="ml-auto flex items-center gap-2 text-[11px]">
              {busy && (
                <span className="status-pill bg-[var(--accent-soft)] text-accent border-transparent capitalize">
                  <Sparkles size={12} />
                  {busy}
                </span>
              )}
              {isStale && (
                <span className="status-pill bg-[var(--warn-soft)] text-[color:var(--warn)] border-transparent">
                  Stale results
                </span>
              )}
              {error && (
                <span className="status-pill bg-[var(--err-soft)] text-[color:var(--err)] border-transparent max-w-[14rem] truncate">
                  {error}
                </span>
              )}
            </div>
          </div>

          <div className="flex lg:hidden gap-1 p-1 rounded-xl bg-[var(--surface-2)] border border-line">
            <button
              type="button"
              className={`flex-1 inline-flex items-center justify-center gap-1.5 py-2 text-xs rounded-lg transition ${
                mobilePane === 'editor' ? 'bg-surface text-ink shadow-panel font-semibold' : 'text-muted'
              }`}
              onClick={() => setMobilePane('editor')}
            >
              <Code2 size={14} /> Editor
            </button>
            <button
              type="button"
              className={`flex-1 inline-flex items-center justify-center gap-1.5 py-2 text-xs rounded-lg transition ${
                mobilePane === 'output' ? 'bg-surface text-ink shadow-panel font-semibold' : 'text-muted'
              }`}
              onClick={() => setMobilePane('output')}
            >
              <PanelsTopLeft size={14} /> Output
            </button>
          </div>
        </div>
      </div>

      <div className="pt-2">
        <PipelineBar
          stages={result?.stages}
          onSelect={(t) => {
            if (t === 'source') {
              setMobilePane('editor');
              return;
            }
            setTab(t as Tab);
            setMobilePane('output');
          }}
        />
      </div>

      <div className="flex-1 min-h-0 px-2 sm:px-3 pb-2 pt-1">
        {diagOpen ? (
          <SplitPane
            orientation="vertical"
            initial={74}
            min={45}
            max={92}
            storageKey="cminor-split-main-diag"
          >
            {[
              <div key="main" className="h-full min-h-0">
                {/* Desktop: drag left/right */}
                <div className="hidden lg:block h-full min-h-0">
                  <SplitPane
                    orientation="horizontal"
                    initial={52}
                    min={22}
                    max={78}
                    storageKey="cminor-split-editor-output"
                  >
                    {[editorPanel, outputPanel]}
                  </SplitPane>
                </div>
                {/* Mobile: one pane at a time */}
                <div className="lg:hidden h-full min-h-0">
                  {mobilePane === 'editor' ? editorPanel : outputPanel}
                </div>
              </div>,
              <div key="diag" className="ide-panel h-full !shadow-panel">
                <button
                  type="button"
                  className="w-full h-10 px-3 flex items-center justify-between text-xs hover:bg-[var(--surface-2)] transition shrink-0"
                  onClick={() => setDiagOpen(false)}
                >
                  <span className="text-muted">
                    <span className="text-ink font-semibold">Diagnostics</span>
                    <span className="mx-2 text-line">·</span>
                    {(isStale ? [] : result?.diagnostics || []).length}
                    {result ? ` · exit ${result.compilerExit ?? '—'} / runtime ${result.runtimeExit ?? '—'}` : ''}
                  </span>
                  <span className="text-[10px] uppercase tracking-wider text-muted">Hide</span>
                </button>
                <div className="flex-1 min-h-0 border-t border-line">
                  <DiagnosticsPanel
                    diagnostics={isStale ? [] : result?.diagnostics || []}
                    result={isStale ? null : result}
                    onNavigate={navigate}
                  />
                </div>
              </div>,
            ]}
          </SplitPane>
        ) : (
          <div className="h-full min-h-0 flex flex-col gap-2">
            <div className="flex-1 min-h-0">
              <div className="hidden lg:block h-full min-h-0">
                <SplitPane
                  orientation="horizontal"
                  initial={52}
                  min={22}
                  max={78}
                  storageKey="cminor-split-editor-output"
                >
                  {[editorPanel, outputPanel]}
                </SplitPane>
              </div>
              <div className="lg:hidden h-full min-h-0">
                {mobilePane === 'editor' ? editorPanel : outputPanel}
              </div>
            </div>
            <button
              type="button"
              className="ide-panel !shadow-panel h-10 px-3 flex items-center justify-between text-xs shrink-0"
              onClick={() => setDiagOpen(true)}
            >
              <span className="text-muted">
                <span className="text-ink font-semibold">Diagnostics</span>
                <span className="mx-2">·</span>
                {(isStale ? [] : result?.diagnostics || []).length}
              </span>
              <span className="text-[10px] uppercase tracking-wider text-muted">Show</span>
            </button>
          </div>
        )}
      </div>

      <footer className="footer-bar">
        <span className="text-accent font-semibold">C Minor</span>
        <span className="hidden sm:inline">backend {capsFields?.backends || result?.backend || 'llvm'}</span>
        <span className="hidden md:inline truncate">
          {capsFields?.target || result?.target || 'x86_64-pc-linux-gnu'}
        </span>
        <span>
          Ln {cursor.line}, Col {cursor.column}
        </span>
        <span className="ml-auto truncate">
          {result?.jobId ? result.jobId.slice(0, 8) : '—'} · {busy || result?.status || 'idle'}
        </span>
      </footer>
    </div>
  );
}
