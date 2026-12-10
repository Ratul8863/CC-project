/** Monaco language registration for C Minor (SRS subset). */
export const CMINOR_LANGUAGE_ID = 'cminor';

export const CMINOR_KEYWORDS = [
  'int',
  'void',
  'if',
  'else',
  'while',
  'for',
  'break',
  'continue',
  'return',
];

export function registerCMinor(monaco: typeof import('monaco-editor')) {
  const languages = monaco.languages.getLanguages();
  if (languages.some((l) => l.id === CMINOR_LANGUAGE_ID)) return;

  monaco.languages.register({ id: CMINOR_LANGUAGE_ID, extensions: ['.cm', '.c'], aliases: ['C Minor'] });
  monaco.languages.setMonarchTokensProvider(CMINOR_LANGUAGE_ID, {
    keywords: CMINOR_KEYWORDS,
    tokenizer: {
      root: [
        [/\/\/.*$/, 'comment'],
        [/\/\*/, 'comment', '@comment'],
        [/\b(?:int|void|if|else|while|for|break|continue|return)\b/, 'keyword'],
        [/\b\d+\b/, 'number'],
        [/[A-Za-z_][\w]*/, 'identifier'],
        [/[{}()\[\]]/, 'delimiter.bracket'],
        [/[;,.]/, 'delimiter'],
        [/==|!=|<=|>=|&&|\|\||[+*\-/%=<>!]/, 'operator'],
        [/"/, 'string', '@string'],
      ],
      comment: [
        [/[^/*]+/, 'comment'],
        [/\*\//, 'comment', '@pop'],
        [/[/*]/, 'comment'],
      ],
      string: [
        [/[^\\"]+/, 'string'],
        [/\\./, 'string.escape'],
        [/"/, 'string', '@pop'],
      ],
    },
  });
  monaco.languages.setLanguageConfiguration(CMINOR_LANGUAGE_ID, {
    comments: { lineComment: '//', blockComment: ['/*', '*/'] },
    brackets: [
      ['{', '}'],
      ['(', ')'],
    ],
    autoClosingPairs: [
      { open: '{', close: '}' },
      { open: '(', close: ')' },
    ],
    surroundingPairs: [
      { open: '{', close: '}' },
      { open: '(', close: ')' },
    ],
  });
}
