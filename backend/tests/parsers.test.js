import { describe, it } from 'node:test';
import assert from 'node:assert/strict';
import { parseTokens } from '../src/compiler/parsers/tokens.js';
import { parseAst } from '../src/compiler/parsers/ast.js';
import { parseSymbols } from '../src/compiler/parsers/symbols.js';
import { parseStudentIr } from '../src/compiler/parsers/ir.js';
import { parseDiagnostics } from '../src/compiler/parsers/diagnostics.js';

describe('parsers', () => {
  it('parses tokens', () => {
    const tokens = parseTokens('1:1\tTOK_INT\tint\n1:5\tIDENT\tmain\n1:3\tEOF\n');
    assert.equal(tokens.length, 3);
    assert.equal(tokens[1].kind, 'IDENT');
    assert.equal(tokens[1].lexeme, 'main');
  });

  it('parses AST tree edges', () => {
    const ast = parseAst('Program @1:1\n  FunctionDef int main(void) @1:1\n    Block @1:1\n');
    assert.equal(ast.nodes.length, 3);
    assert.equal(ast.edges.length, 2);
    assert.equal(ast.edges[0].parent, 'n0');
  });

  it('parses symbols', () => {
    const syms = parseSymbols('function int main(void) scope=0 defined=true @1:1\nlocal int x scope=1 @2:3\n');
    assert.equal(syms[0].kind, 'function');
    assert.equal(syms[0].name, 'main');
    assert.equal(syms[1].name, 'x');
    assert.equal(syms[1].scope, 1);
  });

  it('parses Extended C symbol kinds (global, typedef, enumconst, struct)', () => {
    const syms = parseSymbols(
      [
        'global unsigned_long counter scope=0 @2:15',
        'typedef struct_Point Point scope=0 @3:3',
        'enumconst int RED scope=0 @4:8',
        'struct struct_Point Point scope=0 @1:8',
        'function int main(void) scope=0 defined=true @6:5',
        'param const_char* s scope=1 @7:22',
      ].join('\n'),
    );
    assert.deepEqual(
      syms.map((s) => [s.kind, s.type, s.name]),
      [
        ['global', 'unsigned_long', 'counter'],
        ['typedef', 'struct_Point', 'Point'],
        ['enumconst', 'int', 'RED'],
        ['struct', 'struct_Point', 'Point'],
        ['function', 'int', 'main'],
        ['param', 'const_char*', 's'],
      ],
    );
    assert.equal(syms[0].line, 2);
    assert.equal(syms[0].column, 15);
    assert.ok(syms.every((s) => s.kind !== 'unknown'));
  });

  it('builds CFG from student IR', () => {
    const ir = parseStudentIr(`# C Minor Student IR
func int @main(void) {
entry:
  t1 = sle 1, 5
  br t1, body, end
body:
  jmp entry
end:
  ret 0
}
`);
    assert.equal(ir.cfg.length, 1);
    assert.ok(ir.cfg[0].edges.some((e) => e.kind === 'true'));
    assert.ok(ir.cfg[0].edges.some((e) => e.kind === 'unconditional'));
  });

  it('parses diagnostics', () => {
    const d = parseDiagnostics('input.cm:1:2: error [SYNTAX_ERROR]: unexpected token\n');
    assert.equal(d.length, 1);
    assert.equal(d[0].category, 'SYNTAX_ERROR');
    assert.equal(d[0].line, 1);
  });

  it('parses diagnostics with a Windows drive-letter path', () => {
    const d = parseDiagnostics(
      "C:\\lab\\CC-project\\backend\\.jobs\\abc\\input.cm:3:25: error [NAME_ERROR]: undeclared identifier 'y'\r\n",
    );
    assert.equal(d.length, 1);
    assert.equal(d[0].category, 'NAME_ERROR');
    assert.equal(d[0].path, 'C:\\lab\\CC-project\\backend\\.jobs\\abc\\input.cm');
    assert.equal(d[0].line, 3);
    assert.equal(d[0].column, 25);
  });
});
