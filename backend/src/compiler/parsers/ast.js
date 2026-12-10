/**
 * Parse indented `cminorcc --dump-ast` text into a tree with stable ids.
 * Lines look like: "  FunctionDef int main(void) @1:1"
 */

function parseLine(raw) {
  const indentMatch = raw.match(/^(\s*)/);
  const indent = indentMatch ? indentMatch[1].length : 0;
  const content = raw.trim();
  if (!content) return null;

  let span = null;
  let label = content;
  const at = content.lastIndexOf(' @');
  if (at >= 0) {
    const loc = content.slice(at + 2).match(/^(\d+):(\d+)\s*$/);
    if (loc) {
      span = { line: Number(loc[1]), column: Number(loc[2]) };
      label = content.slice(0, at).trim();
    }
  }

  let category = 'Other';
  if (/^Program\b/.test(label)) category = 'Program';
  else if (/^FunctionDef\b/.test(label)) category = 'Function';
  else if (/^FunctionDecl\b/.test(label)) category = 'Declaration';
  else if (/^LocalDecl\b/.test(label)) category = 'Declaration';
  else if (/^Block\b/.test(label)) category = 'Block';
  else if (/^(If|While|For|Return|Break|Continue|ExprStmt|Assign)\b/.test(label)) category = 'Statement';
  else if (/^(Binary|Unary|Call|Var|IntLit)\b/.test(label)) category = 'Expression';

  return { indent, label, span, category };
}

export function parseAst(text) {
  const nodes = [];
  const edges = [];
  const stack = [];
  let idCounter = 0;

  if (!text) {
    return { rootId: null, nodes, edges, text: '' };
  }

  for (const raw of String(text).split(/\r?\n/)) {
    if (!raw.trim()) continue;
    const parsed = parseLine(raw);
    if (!parsed) continue;

    const id = `n${idCounter++}`;
    const node = {
      id,
      label: parsed.label,
      category: parsed.category,
      span: parsed.span,
      depth: Math.floor(parsed.indent / 2),
    };
    nodes.push(node);

    while (stack.length && stack[stack.length - 1].indent >= parsed.indent) {
      stack.pop();
    }
    if (stack.length) {
      edges.push({ parent: stack[stack.length - 1].id, child: id });
    }
    stack.push({ indent: parsed.indent, id });
  }

  return {
    rootId: nodes.length ? nodes[0].id : null,
    nodes,
    edges,
    text: String(text),
  };
}
