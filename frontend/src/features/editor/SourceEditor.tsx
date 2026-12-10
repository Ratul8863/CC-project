import Editor, { OnMount } from '@monaco-editor/react';
import { useEffect, useRef } from 'react';
import type { Diagnostic } from '../../types/compiler';
import { CMINOR_LANGUAGE_ID, registerCMinor } from '../../utils/cminorLanguage';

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
  };

  useEffect(() => {
    const monaco = monacoRef.current;
    const editor = editorRef.current;
    if (!monaco || !editor) return;
    const model = editor.getModel();
    if (!model) return;
    const markers = diagnostics
      .filter((d) => d.line != null)
      .map((d) => ({
        severity:
          d.severity === 'warning'
            ? monaco.MarkerSeverity.Warning
            : monaco.MarkerSeverity.Error,
        message: `[${d.category}] ${d.message}`,
        startLineNumber: d.line || 1,
        startColumn: d.column || 1,
        endLineNumber: d.line || 1,
        endColumn: (d.column || 1) + Math.max(1, (d.message && 1) || 1),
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
      theme={theme === 'dark' ? 'vs-dark' : 'light'}
      value={value}
      onChange={(v) => onChange(v ?? '')}
      onMount={onMount}
      options={{
        fontFamily: 'JetBrains Mono, Consolas, monospace',
        fontSize: 13,
        minimap: { enabled: false },
        scrollBeyondLastLine: false,
        automaticLayout: true,
        tabSize: 2,
        wordWrap: 'on',
      }}
    />
  );
}
