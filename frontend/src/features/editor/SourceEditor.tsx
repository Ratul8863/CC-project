import Editor, { OnMount } from '@monaco-editor/react';
import { useEffect, useRef } from 'react';
import type { Diagnostic } from '../../types/compiler';
import { CMINOR_LANGUAGE_ID, registerCMinor } from '../../utils/cminorLanguage';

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
      'editorLineNumber.activeForeground': '#3db4d4',
      'editor.selectionBackground': '#1e3a4a',
      'editor.lineHighlightBackground': '#121a27',
      'editorCursor.foreground': '#3db4d4',
      'editorIndentGuide.background': '#1e2a3b',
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
      'editor.selectionBackground': '#d7eef5',
      'editor.lineHighlightBackground': '#f0f6fa',
      'editorCursor.foreground': '#0e6e8c',
      'editorGutter.background': '#fbfdff',
    },
  });
}

export function SourceEditor({
  value,
  onChange,
  diagnostics,
  theme,
  reveal,
}: {
  value: string;
  onChange: (v: string) => void;
  diagnostics: Diagnostic[];
  theme: 'light' | 'dark';
  reveal?: { line: number; column: number } | null;
}) {
  const editorRef = useRef<import('monaco-editor').editor.IStandaloneCodeEditor | null>(null);
  const monacoRef = useRef<typeof import('monaco-editor') | null>(null);

  const onMount: OnMount = (editor, monaco) => {
    editorRef.current = editor;
    monacoRef.current = monaco;
    registerCMinor(monaco);
    defineThemes(monaco);
    monaco.editor.setTheme(theme === 'dark' ? 'cminor-dark' : 'cminor-light');
  };

  useEffect(() => {
    const monaco = monacoRef.current;
    if (!monaco) return;
    monaco.editor.setTheme(theme === 'dark' ? 'cminor-dark' : 'cminor-light');
  }, [theme]);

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
      language={CMINOR_LANGUAGE_ID}
      theme={theme === 'dark' ? 'cminor-dark' : 'cminor-light'}
      value={value}
      onChange={(v) => onChange(v ?? '')}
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
        renderLineHighlight: 'line',
        cursorBlinking: 'smooth',
        smoothScrolling: true,
        bracketPairColorization: { enabled: true },
      }}
    />
  );
}
