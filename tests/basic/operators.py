"""Compare one signed-word operation against an independent host result."""
from pathlib import Path
import subprocess
import sys
import tempfile

tools = Path(__file__).resolve().parents[2]/'bin'
name, index = sys.argv[1:]
pairs = [(0, 1), (1, 1), (-1, 1), (1, -1), (-1, -1), (0, -1),
         (19, 4), (-19, 4), (19, -4), (-19, -4), (3, 9), (-3, 9),
         (2147483647, 1), (-2147483648, 1), (65536, 65536),
         (-2147483648, 2), (7, 2147483647), (-3, -2147483648)]
x, y = pairs[int(index)]
q = abs(x) // abs(y) * (-1 if (x < 0) != (y < 0) else 1)
op, expected = {
    'add': ('+', x+y), 'sub': ('-', x-y), 'mul': ('*', x*y),
    'div': ('/', q), 'mod': ('MOD', x-q*y),
    'lt': ('<', x < y), 'le': ('<=', x <= y), 'gt': ('>', x > y),
    'ge': ('>=', x >= y), 'eq': ('=', x == y), 'ne': ('<>', x != y),
    'and': ('AND', bool(x) and bool(y)), 'or': ('OR', bool(x) or bool(y)),
    'xor': ('XOR', bool(x) != bool(y)),
}[name]
expected = (int(expected) + 2**31) % 2**32 - 2**31
with tempfile.TemporaryDirectory() as work:
    source = Path(work)/'op.bas'
    image = source.with_suffix('.cvm')
    template = Path(__file__).with_name('operator.bas.in').read_text()
    source.write_text(template.replace('@x@', str(x)).replace('@y@', str(y)).replace('@op@', op))
    for mode in ['-g', '-O2']:
        subprocess.run([tools/'cvmcc', mode, source, '-lguest', '-o', image], check=True, timeout=10)
        output = subprocess.check_output([tools/'cvm', image], text=True, timeout=5)
        assert output == f'{expected}\n', (source.read_text(), mode, expected, output)
