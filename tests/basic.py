"""Isolated CLI and cross-language checks for the experimental BASIC front end."""
from pathlib import Path
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[1]
bin_dir = root/'bin'
case = sys.argv[1]


def invoke(tool, *args, data='', success=True):
    result = subprocess.run([bin_dir/tool, *args], text=True, input=data,
                            capture_output=True, timeout=10)
    if (result.returncode == 0) != success:
        raise RuntimeError((args, result.stderr))
    return result.stdout + result.stderr


with tempfile.TemporaryDirectory(prefix='mixed languages ') as folder:
    image = Path(folder)/'program.cvm'
    source = Path(folder)/'example.bas'
    example = root/'examples/basic'
    if case in ('debug', 'release', 'step', 'optimized'):
        flags = {'debug': ['-g'], 'step': ['-g'], 'release': ['-O2'],
                 'optimized': ['-O1', '-g']}[case]
        invoke('cvmcc', *flags, example/'main.bas', example/'shift.c', '-lguest', '-o', image)
        assert invoke('cvm', image) == '42\n'
        if case == 'step':
            out = invoke('cvmdbg', image, data='s\ns\ns\ns\nc\nq\n')
            assert 'shift.c:5' in out and 'main.bas:2' in out, out
            out = invoke('cvmdbg', image, data='s\nn\nlocals\nq\n')
            assert 'value = 42' in out, out
    elif case in ('legacy', 'compact'):
        source.write_text("FUNCTION main()\n LET a = 3\n LET a = a * 4 + 2\n"
                          " RETURN sum(a, -2) / 3 - 4\nEND FUNCTION\n"
                          "FUNCTION sum(a,b)\nRETURN a + b\nEND FUNCTION")
        invoke('cvmcc', '-mcvm1' if case == 'legacy' else '-mcvm2', source, '-o', image)
        assert image.read_bytes()[:4] == (b'CVM1' if case == 'legacy' else b'CVM2')
        invoke('cvm', image)
    elif case == 'direct_calls':
        path = root/'tests/basic/fixtures/direct_calls.bas'
        for target, level in [('-mcvm1', '-O2'), ('-mcvm2', '-O0'),
                              ('-mcvm2', '-O1'), ('-mcvm2', '-O2')]:
            invoke('cvmcc', target, level, path, '-o', image)
            profile = invoke('cvm', '--profile', image)
            counts = {}
            for line in profile.splitlines():
                if line.startswith('opcode '):
                    _, op, count = line.split()
                    counts[op] = int(count)
            if target == '-mcvm2' and level == '-O2':
                assert counts['CALL1'] == counts['CALLD'] == counts['PUSH'] == 2, profile
                assert not counts.get('CALL'), profile
            else:
                assert counts['CALL'] == counts['PUSH'] == 4, profile
        for args in ('', '1', '1,2'):
            source.write_text(f'FUNCTION main()\n RETURN missing({args})\nEND FUNCTION\n')
            message = invoke('cvmcc', '-O2', source, '-o', image, success=False)
            assert str(source)+':2:9:' in message, message
    elif case == 'indexing':
        # Valid compact accesses should never enter the bounds helper.
        path = root/'benchmarks/matrix.bas'
        # The distributed guest archive is CVM2. Inspect legacy object references.
        legacy = invoke('cvmbasic', '-mcvm1', '-O2', path)
        assert legacy.count(' cvm_b_index') == 6, legacy
        for level, frames in [('-O1', 1), ('-O2', 0)]:
            invoke('cvmcc', '-mcvm2', level, path, '-lguest', '-o', image)
            stats = invoke('cvmbench', image, '480960000').split()
            assert int(stats[-1]) == frames, stats
    elif case == 'promotion':
        # Check actual elimination of frame traffic without timing thresholds.
        path = root/'benchmarks/arithmetic.bas'
        for target in ('-mcvm1', '-mcvm2'):
            for level in ('-O0', '-O1', '-O2'):
                code = invoke('cvmbasic', target, level, path)
                entry = next(row.split() for row in code.splitlines() if row.startswith('I 0 '))
                assert (int(entry[4]) == 0) == (level == '-O2'), code
                invoke('cvmcc', target, level, path, '-o', image)
                invoke('cvmbench', image, '3544800801')
    elif case == 'location':
        source.write_text('FUNCTION main()\n RETURN missing(1)\nEND FUNCTION\n')
        message = invoke('cvmcc', source, '-o', image, success=False)
        assert str(source)+':2:9:' in message, message
        assert 'G P ' not in invoke('cvmbasic', '-fno-link-locations', source)
    else:
        bad = {'name': 'unknown', 'overflow': '4294967296', 'nesting': '-'*100+'0',
               'trailing': '2 junk', 'missing': '1+'}
        source.write_text('FUNCTION main()\n RETURN '+bad[case]+'\nEND FUNCTION\n')
        message = invoke('cvmcc', source, '-o', image, success=False)
        assert str(source)+':2:' in message and not image.exists(), message
