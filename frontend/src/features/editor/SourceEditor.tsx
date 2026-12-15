import Editor, { type BeforeMount, type OnMount } from '@monaco-editor/react';
import { useEffect, useRef } from 'react';
import type { Diagnostic } from '../../types/compiler';
import { registerCMinor } from '../../utils/cminorLanguage';
import { formatC } from '../../utils/formatC';

/** Imperative actions the workspace can trigger on the editor. */
export interface EditorHandle {
  format: () => void;
}

function defineThemes(monaco: typeof import('monaco-editor')) {
  monaco.editor.defineTheme('cminor-dark', {
    base: 'vs-dark',
    inherit: true,
    rules: [
      { token: 'comment', foreground: '6b7c8f', fontStyle: 'italic' },
      { token: 'keyword', foreground: '3db4d4', fontStyle: 'bold' },
      { token: 'number', foreground: '3dd68c' },
      { token: 'identifier', foreground: 'e8eef7' },
      { token: 'delimiter', foreground: '8b9bb0' },
      { token: 'operator', foreground: '5ec8e3' },
    ],
    colors: {
      'editor.background': '#0a1018',
      'editor.foreground': '#e8eef7',
      'editorLineNumber.foreground': '#4a5d73',
      'editorLineNumber.activeForeground': '#5ec8e3',
      'editor.selectionBackground': '#1e3a4a',
      'editor.inactiveSelectionBackground': '#152833',
      'editor.lineHighlightBackground': '#152033',
      'editor.lineHighlightBorder': '#2b4a5e',
      'editorCursor.foreground': '#ffffff',
      'editorCursor.background': '#0a1018',
      'editorIndentGuide.background': '#1e2a3b',
      'editorIndentGuide.activeBackground': '#3db4d4',
      'editorGutter.background': '#0a1018',
    },
  });
  monaco.editor.defineTheme('cminor-light', {
    base: 'vs',
    inherit: true,
    rules: [
      { token: 'comment', foreground: '6b7c8f', fontStyle: 'italic' },
      { token: 'keyword', foreground: '0e6e8c', fontStyle: 'bold' },
      { token: 'number', foreground: '0f7a45' },
      { token: 'identifier', foreground: '0b1524' },
      { token: 'operator', foreground: '1286aa' },
    ],
    colors: {
      'editor.background': '#fbfdff',
      'editor.foreground': '#0b1524',
      'editorLineNumber.foreground': '#8b9bb0',
      'editorLineNumber.activeForeground': '#0e6e8c',
      'editor.selectionBackground': '#b9e0ec',
      'editor.inactiveSelectionBackground': '#d7eef5',
      'editor.lineHighlightBackground': '#e4f1f7',
      'editor.lineHighlightBorder': '#0e6e8c55',
      // Near-black caret — teal was too easy to lose on the pale line highlight.
      'editorCursor.foreground': '#0b1524',
      'editorCursor.background': '#fbfdff',
      'editorIndentGuide.background': '#c9d4e2',
      'editorIndentGuide.activeBackground': '#0e6e8c',
      'editorGutter.background': '#f4f7fb',
    },
  });
}

export function SourceEditor({
  value,
  onChange,
  diagnostics,
  theme,
  reveal,
  onRun,
  onSave,
  onReady,
}: {
  value: string;
  onChange: (v: string) => void;
  diagnostics: Diagnostic[];
  theme: 'light' | 'dark';
  reveal?: { line: number; column: number } | null;
  /** Ctrl/Cmd+Enter */
  onRun?: () => void;
  /** Ctrl/Cmd+S */
  onSave?: () => void;
  onReady?: (handle: EditorHandle) => void;
}) {
  const editorRef = useRef<import('monaco-editor').editor.IStandaloneCodeEditor | null>(null);
  const monacoRef = useRef<typeof import('monaco-editor') | null>(null);
  // Keybindings are registered once; keep the latest callbacks in refs.
  const runRef = useRef(onRun);
  const saveRef = useRef(onSave);
  runRef.current = onRun;
  saveRef.current = onSave;

  const monacoTheme = theme === 'dark' ? 'cminor-dark' : 'cminor-light';

  const beforeMount: BeforeMount = (monaco) => {
    registerCMinor(monaco);
    defineThemes(monaco);
  };

  const onMount: OnMount = (editor, monaco) => {
    editorRef.current = editor;
    monacoRef.current = monaco;
    defineThemes(monaco);
    monaco.editor.setTheme(monacoTheme);
    editor.updateOptions({
      cursorWidth: 2,
      cursorBlinking: 'blink',
      cursorStyle: 'line',
      renderLineHighlight: 'all',
    });
    editor.addCommand(monaco.KeyMod.CtrlCmd | monaco.KeyCode.Enter, () => runRef.current?.());
    editor.addCommand(monaco.KeyMod.CtrlCmd | monaco.KeyCode.KeyS, () => saveRef.current?.());
    onReady?.({
      format: () => {
        const model = editor.getModel();
        if (!model) return;
        const before = model.getValue();
        const after = formatC(before);
        if (after === before) return;
        // executeEdits keeps the change on the undo stack (Ctrl+Z restores).
        editor.pushUndoStop();
        editor.executeEdits('format', [{ range: model.getFullModelRange(), text: after }]);
        editor.pushUndoStop();
      },
    });
  };

  useEffect(() => {
    const monaco = monacoRef.current;
    const editor = editorRef.current;
    if (!monaco) return;
    defineThemes(monaco);
    monaco.editor.setTheme(monacoTheme);
    editor?.updateOptions({
      cursorWidth: 2,
      cursorBlinking: 'blink',
      cursorStyle: 'line',
      renderLineHighlight: 'all',
    });
  }, [monacoTheme]);

  useEffect(() => {
    const monaco = monacoRef.current;
    const editor = editorRef.current;
    if (!monaco || !editor) return;
    const model = editor.getModel();
    if (!model) return;
    const markers = diagnostics
      .filter((d) => d.line != null)
      .map((d) => ({
        severity: d.severity === 'warning' ? monaco.MarkerSeverity.Warning : monaco.MarkerSeverity.Error,
        message: `[${d.category}] ${d.message}`,
        startLineNumber: d.line || 1,
        startColumn: d.column || 1,
        endLineNumber: d.line || 1,
        endColumn: (d.column || 1) + 1,
      }));
    monaco.editor.setModelMarkers(model, 'cminor', markers);
  }, [diagnostics]);

  useEffect(() => {
    if (!reveal || !editorRef.current) return;
    editorRef.current.revealPositionInCenter({ lineNumber: reveal.line, column: reveal.column });
    editorRef.current.setPosition({ lineNumber: reveal.line, column: reveal.column });
    editorRef.current.focus();
  }, [reveal]);

  return (
    <Editor
      height="100%"
      language="c"
      theme={monacoTheme}
      value={value}
      onChange={(v) => onChange(v ?? '')}
      beforeMount={beforeMount}
      onMount={onMount}
      options={{
        fontFamily: 'JetBrains Mono, Consolas, monospace',
        fontSize: 13,
        fontLigatures: true,
        lineHeight: 21,
        minimap: { enabled: false },
        scrollBeyondLastLine: false,
        automaticLayout: true,
        tabSize: 2,
        wordWrap: 'on',
        padding: { top: 12, bottom: 12 },
        renderLineHighlight: 'all',
        cursorStyle: 'line',
        cursorWidth: 2,
        cursorBlinking: 'blink',
        smoothScrolling: true,
        bracketPairColorization: { enabled: true },
      }}
    />
  );
}
