import { lazy, Suspense, useEffect, useRef, useState } from 'react';
import { useQuery } from '@tanstack/react-query';
import {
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
  WandSparkles,
} from 'lucide-react';
import { api, type ExampleItem } from '../services/api';
import type { CompileResult } from '../types/compiler';
import { SourceEditor, type EditorHandle } from '../features/editor/SourceEditor';
import { PipelineBar } from '../features/compiler/PipelineBar';
import { TOOLBAR_TITLES, WORKSPACE_TABS, type WorkspaceTab } from '../features/compiler/stageMeta';
import { TokenViewer } from '../features/tokens/TokenViewer';
import { SymbolViewer } from '../features/symbols/SymbolViewer';
import { IrViewer } from '../features/ir/IrViewer';
import { OptimizedIrViewer } from '../features/ir/OptimizedIrViewer';
import { ArtifactMenu } from '../features/artifacts/ArtifactMenu';
import { buildArtifactLinks } from '../utils/artifacts';
import { CodeArtifactViewer } from '../features/ir/CodeArtifactViewer';
import { DiagnosticsPanel } from '../features/diagnostics/DiagnosticsPanel';
import { ExecutionPanel } from '../features/execution/ExecutionPanel';
import { SplitPane } from '../components/SplitPane';
import { useTheme } from '../hooks/useTheme';
import {
  DEFAULT_SOURCES,
  DEFAULT_STDIN,
  LANG_LABELS,
  LANG_SHORT,
  LANG_STORAGE_KEY,
  filenameForLang,
  isLangMode,
  langFromFilename,
  loadLang,
  type LangMode,
} from '../utils/language';
import { STDIN_MAX_BYTES } from '../features/execution/ExecutionPanel';

// Graph views pull in @xyflow/react; load them only when their tab is opened.
const AstViewer = lazy(() => import('../features/ast/AstViewer').then((m) => ({ default: m.AstViewer })));
const CfgViewer = lazy(() => import('../features/cfg/CfgViewer').then((m) => ({ default: m.CfgViewer })));
const viewFallback = <div className="p-4 text-xs text-muted">Loading view…</div>;

const DRAFT_KEY = 'cminor-studio-draft';
const STDIN_KEY = 'cminor-studio-stdin';

type Tab = WorkspaceTab;
type MobilePane = 'editor' | 'output';

export function WorkspacePage() {
  const { theme } = useTheme();
  const [lang, setLangState] = useState<LangMode>(() => loadLang(localStorage));
  const [source, setSource] = useState(() => localStorage.getItem(DRAFT_KEY) || DEFAULT_SOURCES[loadLang(localStorage)]);
  const [filename, setFilename] = useState(() => filenameForLang('untitled', loadLang(localStorage)));
  const [stdin, setStdin] = useState(() => localStorage.getItem(STDIN_KEY) ?? DEFAULT_STDIN[loadLang(localStorage)]);
  const editorHandle = useRef<EditorHandle | null>(null);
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

  useEffect(() => {
    localStorage.setItem(STDIN_KEY, stdin);
  }, [stdin]);

  const setLang = (next: LangMode) => {
    setLangState(next);
    localStorage.setItem(LANG_STORAGE_KEY, next);
    setFilename((f) => filenameForLang(f, next));
  };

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
      if (kind === 'run' && new TextEncoder().encode(stdin).length > STDIN_MAX_BYTES) {
        throw new Error('Input (stdin) exceeds the 64 KiB limit');
      }
      const res =
        kind === 'run'
          ? await api.run(source, lang, lang === 'c17' ? stdin : '', ac.signal)
          : await api[kind](source, lang, ac.signal);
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
    const implied = langFromFilename(file.name);
    if (implied) {
      setLangState(implied);
      localStorage.setItem(LANG_STORAGE_KEY, implied);
    }
    setSource(text);
    setFilename(implied ? file.name : filenameForLang(file.name, lang));
    setResult(null);
    setCompiledSource(null);
  };

  const downloadSource = () => {
    const blob = new Blob([source], { type: 'text/plain' });
    const url = URL.createObjectURL(blob);
    const a = document.createElement('a');
    a.href = url;
    a.download = filenameForLang(filename, lang);
    a.click();
    URL.revokeObjectURL(url);
  };

  // Ctrl/Cmd+Enter = Run and Ctrl/Cmd+S = Save when focus is outside the editor
  // (inside Monaco the editor's own keybindings handle them).
  const runRefFn = useRef<() => void>(() => {});
  const saveRefFn = useRef<() => void>(() => {});
  runRefFn.current = () => {
    if (!busy) void runAction('run');
  };
  saveRefFn.current = downloadSource;
  useEffect(() => {
    const onKey = (e: KeyboardEvent) => {
      if (!(e.ctrlKey || e.metaKey)) return;
      if ((e.target as HTMLElement | null)?.closest?.('.monaco-editor')) return;
      if (e.key === 'Enter') {
        e.preventDefault();
        runRefFn.current();
      } else if (e.key.toLowerCase() === 's') {
        e.preventDefault();
        saveRefFn.current();
      }
    };
    window.addEventListener('keydown', onKey);
    return () => window.removeEventListener('keydown', onKey);
  }, []);

  const exampleGroups = (examplesQ.data?.examples || [])
    .filter((x) => x.available)
    .reduce<Record<LangMode, ExampleItem[]>>(
      (acc, ex) => {
        acc[isLangMode(ex.lang) ? ex.lang : 'cminor'].push(ex);
        return acc;
      },
      { cminor: [], c17: [] },
    );

  const capsFields = (capsQ.data as { capabilities?: { fields?: Record<string, string> } })?.capabilities?.fields;
  const targetLabel = result?.target || capsFields?.target || 'x86_64-pc-linux-gnu';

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
          onRun={() => runRefFn.current()}
          onSave={() => saveRefFn.current()}
          onReady={(h) => {
            editorHandle.current = h;
          }}
        />
      </div>
    </section>
  );

  const outputPanel = (
    <section key="output" className="ide-panel h-full">
      <div className="ide-panel-head !py-1.5">
        <div className="flex gap-1 overflow-x-auto w-full pr-1" role="tablist" aria-label="Compiler stages">
          {WORKSPACE_TABS.map((t) => (
            <button
              key={t.id}
              type="button"
              role="tab"
              aria-selected={tab === t.id}
              className={`tab-chip ${tab === t.id ? 'tab-chip-active' : ''}`}
              title={t.description}
              onClick={() => setTab(t.id)}
            >
              {t.label}
            </button>
          ))}
        </div>
      </div>
      <div className="flex-1 min-h-0 bg-[var(--surface-2)]">
        {tab === 'tokens' && (
          <TokenViewer tokens={isStale ? [] : result?.tokens || []} onNavigate={navigate} />
        )}
        {tab === 'ast' && (
          <Suspense fallback={viewFallback}>
            <AstViewer ast={isStale ? null : result?.ast || null} onNavigate={navigate} />
          </Suspense>
        )}
        {tab === 'symbols' && (
          <SymbolViewer symbols={isStale ? [] : result?.symbols || []} onNavigate={navigate} />
        )}
        {tab === 'ir' && <IrViewer studentIr={isStale ? null : result?.studentIr || null} />}
        {tab === 'opt' && (
          <OptimizedIrViewer
            lang={isLangMode(result?.lang) && !isStale ? result.lang : lang}
            studentIr={isStale ? null : result?.studentIr || null}
            optimizedIr={isStale ? null : result?.optimizedIr || null}
            onSwitchToC17={() => {
              setLang('c17');
              setResult(null);
              setCompiledSource(null);
            }}
          />
        )}
        {tab === 'cfg' && (
          <Suspense fallback={viewFallback}>
            <CfgViewer cfg={isStale ? [] : result?.cfg || []} />
          </Suspense>
        )}
        {tab === 'llvm' && (
          <CodeArtifactViewer
            title="LLVM IR"
            description="Our compiler translates Student IR into LLVM Intermediate Representation, which the LLVM backend uses to generate native assembly."
            details={
              <>
                <p>
                  <strong className="text-ink font-medium">Student IR → LLVM IR</strong> lowering is student-developed
                  logic in this project.
                </p>
                <p>Press Compile or Run to produce LLVM IR. Analyze alone stops after Student IR.</p>
              </>
            }
            code={isStale ? null : result?.llvmIr}
            filename="output.ll"
            emptyHint="Press Compile or Run to lower Student IR into LLVM IR."
          />
        )}
        {tab === 'asm' && (
          <CodeArtifactViewer
            title="Assembly"
            description="Processor-specific assembly instructions generated from LLVM IR using the LLVM llc backend."
            details={
              <>
                <p>
                  Target: <span className="font-mono text-ink">{targetLabel}</span>
                </p>
                <p>
                  <strong className="text-ink font-medium">LLVM IR → Assembly</strong> uses external LLVM{' '}
                  <code className="font-mono">llc</code>. Assembling and linking use the approved host toolchain
                  (GCC).
                </p>
              </>
            }
            code={isStale ? null : result?.assembly}
            filename="output.s"
            emptyHint="Press Compile or Run to generate assembly with LLVM llc."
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
            lang={lang}
            stdin={stdin}
            onStdinChange={setStdin}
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
            <div className="toolbar-group" role="group" aria-label="File">
              <button
                type="button"
                className="toolbar-btn"
                title={TOOLBAR_TITLES.new}
                onClick={() => {
                  setSource(DEFAULT_SOURCES[lang]);
                  setFilename(filenameForLang('untitled', lang));
                  setStdin(DEFAULT_STDIN[lang]);
                  setResult(null);
                  setCompiledSource(null);
                }}
              >
                <FilePlus size={14} />
                <span className="hidden sm:inline">New</span>
              </button>
              <button
                type="button"
                className="toolbar-btn"
                title={TOOLBAR_TITLES.open}
                onClick={() => fileRef.current?.click()}
              >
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
              <button type="button" className="toolbar-btn" title={TOOLBAR_TITLES.save} onClick={downloadSource}>
                <Save size={14} />
                <span className="hidden sm:inline">Save</span>
              </button>
            </div>

            <span className="toolbar-divider hidden sm:block" aria-hidden />

            <div className="toolbar-group" role="group" aria-label="Language and examples">
              <select
                className="select-field max-w-[9rem] sm:max-w-[11rem]"
                aria-label="Language mode"
                title={TOOLBAR_TITLES.lang}
                value={lang}
                onChange={(e) => {
                  if (isLangMode(e.target.value)) {
                    setLang(e.target.value);
                    setResult(null);
                    setCompiledSource(null);
                  }
                }}
              >
                <option value="cminor">{LANG_LABELS.cminor}</option>
                <option value="c17">{LANG_LABELS.c17}</option>
              </select>
              <select
                className="select-field max-w-[10rem] sm:max-w-[15rem]"
                defaultValue=""
                title={TOOLBAR_TITLES.example}
                aria-label="Load example"
                onChange={async (e) => {
                  const id = e.target.value;
                  e.target.value = '';
                  if (!id) return;
                  try {
                    const ex = await api.example(id);
                    const listed = examplesQ.data?.examples.find((x) => x.id === id);
                    const exLang: LangMode = isLangMode(ex.example.lang)
                      ? ex.example.lang
                      : isLangMode(listed?.lang)
                        ? listed.lang
                        : 'cminor';
                    setLangState(exLang);
                    localStorage.setItem(LANG_STORAGE_KEY, exLang);
                    setSource(ex.example.source);
                    setFilename(filenameForLang(id, exLang));
                    setStdin(ex.example.stdin ?? listed?.stdin ?? '');
                    setResult(null);
                    setCompiledSource(null);
                  } catch (err) {
                    setError((err as Error).message || 'Could not load example');
                  }
                }}
              >
                <option value="">Load example…</option>
                {(['cminor', 'c17'] as const).map((g) =>
                  exampleGroups[g].length ? (
                    <optgroup key={g} label={LANG_LABELS[g]}>
                      {exampleGroups[g].map((ex) => (
                        <option key={ex.id} value={ex.id}>
                          {ex.title}
                        </option>
                      ))}
                    </optgroup>
                  ) : null,
                )}
              </select>
              <button
                type="button"
                className="toolbar-btn"
                title={TOOLBAR_TITLES.format}
                onClick={() => editorHandle.current?.format()}
              >
                <WandSparkles size={14} />
                <span className="hidden md:inline">Format</span>
              </button>
            </div>

            <span className="toolbar-divider hidden sm:block" aria-hidden />

            <div className="toolbar-group" role="group" aria-label="Compiler actions">
              <button
                type="button"
                className="toolbar-btn"
                disabled={!!busy}
                title={TOOLBAR_TITLES.check}
                onClick={() => runAction('check')}
              >
                <CheckCircle2 size={14} />
                <span className="hidden sm:inline">Check</span>
              </button>
              <button
                type="button"
                className="toolbar-btn toolbar-btn-primary"
                disabled={!!busy}
                title={TOOLBAR_TITLES.analyze}
                onClick={() => runAction('analyze')}
              >
                <RefreshCw size={14} className={busy === 'analyze' ? 'animate-spin' : ''} />
                Analyze
              </button>
              <button
                type="button"
                className="toolbar-btn"
                disabled={!!busy}
                title={TOOLBAR_TITLES.compile}
                onClick={() => runAction('compile')}
              >
                <Hammer size={14} />
                <span className="hidden sm:inline">Compile</span>
              </button>
              <button
                type="button"
                className="toolbar-btn toolbar-btn-run"
                disabled={!!busy}
                title={TOOLBAR_TITLES.run}
                onClick={() => runAction('run')}
              >
                <Play size={14} />
                Run
              </button>
              <button
                type="button"
                className="toolbar-btn"
                disabled={!busy}
                title={TOOLBAR_TITLES.stop}
                onClick={() => abortRef.current?.abort()}
              >
                <Square size={14} />
                <span className="hidden md:inline">Stop</span>
              </button>
              <ArtifactMenu links={buildArtifactLinks(result, api.artifactUrl)} />
            </div>

            <div className="ml-auto flex items-center gap-2 text-[11px]">
              {busy && (
                <span className="status-pill bg-[var(--accent-soft)] text-accent border-transparent capitalize">
                  <Sparkles size={12} />
                  {busy}
                </span>
              )}
              {isStale && (
                <span
                  className="status-pill bg-[var(--warn-soft)] text-[color:var(--warn)] border-transparent"
                  title="Source changed since the last compiler response. Re-run Analyze, Compile, or Run."
                >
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
        <span className="text-accent font-semibold">{LANG_SHORT[isLangMode(result?.lang) ? result.lang : lang]}</span>
        <span className="hidden sm:inline">backend {capsFields?.backends || result?.backend || 'llvm'}</span>
          <span className="hidden md:inline truncate">{targetLabel}</span>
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
