"""Reject FP/SIMD instructions in the linked interrupt call graph.

Direct calls and cross-function branches are traversed. The formatter's only
indirect call is its output callback, fixed to log.c:emit on this call graph;
scan emit as an explicit root and fail closed on other indirect calls/jumps.
"""
import re
import subprocess
import sys

dump = subprocess.check_output([sys.argv[1], '-d', '--no-show-raw-insn', sys.argv[2]], text=True)
functions = {}
current = None
for line in dump.splitlines():
    symbol = re.match(r'^[0-9a-f]+ <([^>]+)>:', line)
    if symbol:
        current = symbol[1]
        if current in functions:
            raise SystemExit('Ambiguous interrupt symbol: ' + current)
        functions[current] = []
    elif current and re.match(r'^\s*[0-9a-f]+:', line):
        functions[current].append(line)

pending = ['isr_handler', 'irq_handler', 'emit']
pending += [name for name in functions if re.fullmatch(r'(?:isr|irq)\d+|(?:isr|irq)_common_stub(?:_iret)?', name)]
checked = set()
while pending:
    name = pending.pop()
    if name in checked:
        continue
    if name not in functions:
        raise SystemExit('Unresolved interrupt callee: ' + name)
    checked.add(name)
    for line in functions[name]:
        instruction = line.split(':', 1)[1].strip()
        mnemonic = instruction.split()[0]
        if (mnemonic.startswith(('f', 'v')) or
                mnemonic in ('wait', 'emms', 'ldmxcsr', 'stmxcsr', 'xsave', 'xrstor', 'xsaveopt', 'xsavec', 'xsaves', 'xrstors') or
                re.search(r'%(?:st|mm|xmm|ymm|zmm|k[0-7])', instruction)):
            raise SystemExit('Prohibited interrupt instruction in ' + name + ': ' + instruction)
        if mnemonic.startswith('call') or mnemonic.startswith('j'):
            target = re.search(r'<([^>]+)>', instruction)
            if target:
                callee = target[1].split('+')[0]
                if callee != name:
                    pending.append(callee)
            elif '*' in instruction:
                # GCC may also lower formatter dispatch into an internal jump table.
                if name not in ('format_vwrite', 'number'):
                    raise SystemExit('Unreviewed indirect interrupt transfer in ' + name + ': ' + instruction)
            else:
                raise SystemExit('Unresolved interrupt transfer in ' + name + ': ' + instruction)
print('Integer-only interrupt call graph verified (' + str(len(checked)) + ' functions): ' + ', '.join(sorted(checked)))
