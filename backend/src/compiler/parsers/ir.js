/**
 * Parse Student TAC IR text into structured instructions + CFG blocks.
 */

export function parseStudentIr(text) {
  const source = String(text || '');
  const functions = [];
  let current = null;
  let block = null;
  let instrIndex = 0;

  const ensureBlock = (label) => {
    if (!current) return null;
    let b = current.blocks.find((x) => x.label === label);
    if (!b) {
      b = { id: `${current.name}:${label}`, label, instructions: [], successors: [] };
      current.blocks.push(b);
    }
    return b;
  };

  for (const raw of source.split(/\r?\n/)) {
    const line = raw.trimEnd();
    const trimmed = line.trim();
    if (!trimmed) continue;

    const funcMatch = trimmed.match(/^func\s+(\S+)\s+@([A-Za-z_][\w]*)\((.*)\)\s*\{$/);
    if (funcMatch) {
      current = {
        name: funcMatch[2],
        returnType: funcMatch[1],
        params: funcMatch[3],
        locals: [],
        blocks: [],
        text: [],
      };
      functions.push(current);
      block = null;
      continue;
    }

    if (trimmed === '}') {
      current = null;
      block = null;
      continue;
    }

    if (!current) continue;
    current.text.push(line);

    const localsMatch = trimmed.match(/^locals:\s*(.*)$/);
    if (localsMatch) {
      current.locals = localsMatch[1]
        .split(',')
        .map((s) => s.trim())
        .filter(Boolean);
      continue;
    }

    if (/^[A-Za-z_.][\w.]*:$/.test(trimmed)) {
      const label = trimmed.slice(0, -1);
      block = ensureBlock(label);
      continue;
    }

    if (!block) {
      block = ensureBlock('entry');
    }

    const instr = {
      index: instrIndex++,
      text: trimmed,
      opcode: null,
      result: null,
      operands: [],
      labels: [],
    };

    let m;
    if ((m = trimmed.match(/^jmp\s+(\S+)$/))) {
      instr.opcode = 'jmp';
      instr.labels = [m[1]];
      block.successors.push({ to: m[1], kind: 'unconditional' });
    } else if ((m = trimmed.match(/^br\s+(\S+),\s*(\S+),\s*(\S+)$/))) {
      instr.opcode = 'br';
      instr.operands = [m[1]];
      instr.labels = [m[2], m[3]];
      block.successors.push({ to: m[2], kind: 'true' }, { to: m[3], kind: 'false' });
    } else if ((m = trimmed.match(/^ret\s+(.+)$/))) {
      instr.opcode = 'ret';
      instr.operands = [m[1]];
    } else if ((m = trimmed.match(/^alloca\s+(\S+)$/))) {
      instr.opcode = 'alloca';
      instr.operands = [m[1]];
    } else if ((m = trimmed.match(/^store\s+(.+)\s+->\s+(\S+)$/))) {
      instr.opcode = 'store';
      instr.operands = [m[1].trim(), m[2]];
    } else if ((m = trimmed.match(/^(\S+)\s+=\s+load\s+(\S+)$/))) {
      instr.opcode = 'load';
      instr.result = m[1];
      instr.operands = [m[2]];
    } else if ((m = trimmed.match(/^(\S+)\s+=\s+call\s+@([^(]+)\((.*)\)$/))) {
      instr.opcode = 'call';
      instr.result = m[1];
      instr.operands = [`@${m[2]}`, ...m[3].split(',').map((s) => s.trim()).filter(Boolean)];
    } else if ((m = trimmed.match(/^call\s+@([^(]+)\((.*)\)$/))) {
      instr.opcode = 'call';
      instr.operands = [`@${m[1]}`, ...m[2].split(',').map((s) => s.trim()).filter(Boolean)];
    } else if ((m = trimmed.match(/^(\S+)\s+=\s+(\S+)\s+(.+)$/))) {
      instr.opcode = m[2];
      instr.result = m[1];
      instr.operands = m[3].split(',').map((s) => s.trim()).filter(Boolean);
    } else {
      instr.opcode = 'other';
    }

    block.instructions.push(instr);
  }

  const cfg = functions.map((fn) => {
    const edges = [];
    for (const b of fn.blocks) {
      const seen = new Set();
      for (const s of b.successors) {
        const key = `${b.label}->${s.to}:${s.kind}`;
        if (seen.has(key)) continue;
        seen.add(key);
        edges.push({
          from: b.id,
          to: `${fn.name}:${s.to}`,
          kind: s.kind,
          fromLabel: b.label,
          toLabel: s.to,
        });
      }
      // fallthrough: if last instr is not terminator and next block exists
      const last = b.instructions[b.instructions.length - 1];
      const isTerm = last && ['jmp', 'br', 'ret'].includes(last.opcode);
      if (!isTerm && b.successors.length === 0) {
        const idx = fn.blocks.indexOf(b);
        if (idx >= 0 && idx + 1 < fn.blocks.length) {
          const next = fn.blocks[idx + 1];
          edges.push({
            from: b.id,
            to: next.id,
            kind: 'fallthrough',
            fromLabel: b.label,
            toLabel: next.label,
          });
        }
      }
    }
    return {
      function: fn.name,
      blocks: fn.blocks.map(({ id, label, instructions }) => ({ id, label, instructions })),
      edges,
    };
  });

  return {
    text: source,
    functions: functions.map((fn) => ({
      name: fn.name,
      returnType: fn.returnType,
      params: fn.params,
      locals: fn.locals,
      text: fn.text.join('\n'),
    })),
    instructions: functions.flatMap((fn) =>
      fn.blocks.flatMap((b) =>
        b.instructions.map((ins) => ({
          ...ins,
          function: fn.name,
          block: b.label,
        })),
      ),
    ),
    cfg,
  };
}
