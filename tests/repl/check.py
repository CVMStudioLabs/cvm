"""Small, isolated checks against the staged SDK."""
import sys
from pathlib import Path

tools = Path(sys.argv[1]).resolve()
sys.path.insert(0, str(tools))
import studio_repl as repl

case = sys.argv[2]
if case == 'journal':
    j = repl.Journal('basic')
    assert j.feed('IF x THEN', lambda s: True) is None
    assert j.feed('END IF', lambda s: False) == 'IF x THEN\nEND IF'
    assert not j.cells and not j.draft
    j.commit('PRINT 1')
    assert not repl.Journal('c').cells
    try:
        repl.Journal('unknown')
    except repl.SessionError:
        pass
    else:
        raise AssertionError('accepted unknown language')

if case == 'span':
    import subprocess
    out = subprocess.check_output([tools/'cvmscan'], input=b'  int int2 = _ab3;\n')
    assert out.splitlines()[:4] == [b'1:3 kw int', b'1:7 id int2', b'1:12 op =', b'1:14 id _ab3']

if case == 'tokens':
    import subprocess
    obj = subprocess.check_output([tools/'cvmbasic', Path(__file__).with_name('tokens.bas')])
    assert b'B 1 34' in obj and b' 21 ' in obj

if case == 'link':
    import subprocess
    import tempfile
    import struct
    with tempfile.TemporaryDirectory() as folder:
        root = Path(folder)
        previous = []
        for i in (1, 2):
            source = root/'new.cvo'
            source.write_text(f'CVO2\nD x{i} 4\nL cell{i}\nI 0 1 0 0 -\nI 1 0 {i} 0 -\nI 31 0 0 0 -\n')
            out = root/f'{i}.cvr'
            data = subprocess.check_output([tools/'cvmld', '--session', f'cell{i}', out, *previous, source])
            assert struct.unpack_from('<II', data, 4) == (1+3*(i-1), 16+4*i)
            assert out.read_text().count('L cell') == i
            previous = [out]

def script(language, source, *args):
    import subprocess
    return subprocess.run([sys.executable, tools/'cvmrepl', '-l', language, *args],
                          input=source, text=True, capture_output=True, timeout=25)

if case == 'basic':
    result = script('basic', Path(__file__).with_name('counter.bas').read_text())
    assert not result.returncode and result.stdout == '21\n42\n21\n', result
if case == 'recovery':
    result = script('basic', 'DIM n = 7\nPRINT )\nmissing(n)\nPRINT n\n')
    assert result.returncode and 'undefined symbol' in result.stderr and result.stdout == '7\n', result

if case == 'c':
    result = script('c', Path(__file__).with_name('counter.c').read_text())
    assert not result.returncode and result.stdout == '42\n21\n', result
if case == 'duplicate':
    result = script('c', 'int x = 7;\nint x = 8;\nputs("{");\nx\n')
    assert result.returncode and 'Duplicate' in result.stderr and result.stdout == '{\n7\n', result

if case.startswith('export-'):
    import tempfile
    import subprocess
    language = case.split('-')[1]
    ext = 'bas' if language == 'basic' else 'c'
    with tempfile.TemporaryDirectory() as directory:
        src = Path(__file__).with_name('counter.'+ext)
        dest = Path(directory)/('my example.'+ext)
        result = script(language, f':load {src}\n:export {dest}\n')
        assert not result.returncode, result
        image = dest.with_suffix('.cvm')
        subprocess.run([tools/'cvmcc', dest, '-lguest', '-o', image], check=True)
        assert subprocess.check_output([tools/'cvm', image], text=True) == result.stdout.split('Saved ')[0]
        session = repl.Session(language)
        try:
            expected = session.command(":load " + str(src))
            dest.write_text(session.export(flat=True))
            assert "example_step_" not in dest.read_text()
            subprocess.run([tools/"cvmcc", dest, "-lguest", "-o", image], check=True)
            assert subprocess.check_output([tools/"cvm", image], text=True) == expected
        finally:
            session.close()
        zero = 'int zero = 0;' if language == 'c' else 'DIM zero = 0'
        init = 'int answer = 42 / zero;' if language == 'c' else 'DIM answer = 42 / zero'
        src = Path(directory)/'fault.txt'
        src.write_text(zero+'\n'+init+'\nanswer * 2\n')
        for correction, value in [(':retry answer = 21'+(';' if language == 'c' else ''), '42'),
                                  (':skip', '0')]:
            session = repl.Session(language)
            try:
                try:
                    session.load_file(src)
                    assert False
                except repl.SessionError as exc:
                    assert 'Division by zero' in str(exc)
                notice = session.command(correction)
                if correction == ':skip':
                    assert 'answer = 0 (retained)' in notice, notice
                else:
                    assert 'Correction accepted.\nanswer = 21\n1 submission remaining.' in notice, notice
                assert session.command(':resume').strip() == value
                for flat in (False, True):
                    dest.write_text(session.export(flat))
                    assert '42 / zero' not in dest.read_text()
                    subprocess.run([tools/'cvmcc', dest, '-lguest', '-o', image], check=True)
                    assert subprocess.check_output([tools/'cvm', image], text=True).strip() == value
            finally:
                session.close()

if case == 'history':
    result = script('basic', 'DIM x = 3\n:type X\n:history\n:reset\n:vars\n')
    assert result.stdout == 'INTEGER\n1  DIM x = 3\nSession reset\nNo declarations yet.\n', result

if case.startswith('sim-'):
    language = case[4:]
    file = 'board.c' if language == 'c' else 'board.bas'
    result = script(language, Path(__file__).with_name(file).read_text(), '--target', 'sim')
    assert not result.returncode, result
    assert result.stdout.startswith('GP25 HIGH') and result.stdout.endswith('writes=2\n'), result
    assert 'GP25 LOW' in result.stdout
    if language == 'basic':
        assert result.stdout.count('time=250 ms writes=1') == 2 and '\n250\n' in result.stdout

    import tempfile
    with tempfile.TemporaryDirectory() as directory:
        source = Path(directory)/'led.txt'
        toggle = ('#include <hal/board.h>\ngpio_toggle(CVM_LED_GREEN);' if language == 'c'
                  else 'GPIO_TOGGLE LED_GREEN')
        read = 'gpio_get(CVM_LED_GREEN)' if language == 'c' else 'PRINT GPIO_GET(LED_GREEN)'
        source.write_text(toggle+'\nmissing_name\n'+read+'\n')
        for action in (':retry 6*7', ':skip'):
            result = script(language, f':load {source}\n:pending\n:resume\n{action}\n:resume\n:board\n',
                            '--target', 'sim')
            assert 'Rejected ' in result.stdout and 'Pending ' in result.stdout, result
            assert 'File stopped' in result.stderr and '1\nGP25 HIGH' in result.stdout, result
            assert result.stdout.endswith('writes=1\n'), result

if case.startswith('debug-'):
    lang = case[6:]
    src = 'debug.c' if lang == 'c' else 'debug.bas'
    result = script(lang, Path(__file__).with_name(src).read_text())
    assert not result.returncode, result
    assert 'Paused at 1:2' in result.stdout and 'n = 21' in result.stdout, result
    assert result.stdout.endswith('42\n'), result

    import tempfile
    with tempfile.TemporaryDirectory() as directory:
        path = Path(directory)/'many.txt'
        path.write_text('6*7\n9+4\n111\n')
        result = script(lang, f':debug\n:load {path}\n:history\n:continue\n:resume\n:history\n')
        assert not result.returncode and '2 remaining' in result.stdout, result
        assert '42\n13\n111\n1  6*7\n2  9+4\n3  111' in result.stdout, result
        assert result.stdout.count('\n111\n') == 1

        path.write_text('1 / 0\n12345\n')
        for start in (f':load {path}\n', f':debug\n:load {path}\n:continue\n'):
            result = script(lang, start + ':resume\n:pending\n:retry 6*7\n:resume\n')
            assert 'File stopped' in result.stderr and 'Pending ' in result.stdout, result
            assert result.stdout.endswith('42\n12345\n') and result.stdout.count('\n12345\n') == 1, result
            result = script(lang, start + ':retry\n:skip\n:resume\n')
            assert 'Skipped failed' in result.stdout and result.stdout.endswith('12345\n'), result

        for first in ('6*7', '1/0'):
            path.write_text(first+'\n12345\n')
            result = script(lang, f'21\n:debug\n:load {path}\n:continue\n:discard\n:resume\n:history\n')
            assert 'Discarded 1' in result.stdout and '12345' not in result.stdout, result
            assert '1  21' in result.stdout and 'No pending file' in result.stderr, result

        declaration = 'int answer = 42 / zero;' if lang == 'c' else 'DIM answer = 42 / zero'
        zero = 'int zero = 0;' if lang == 'c' else 'DIM zero = 0'
        duplicate = zero.upper() if lang == 'basic' else zero
        path.write_text('12345\n'+zero+'\n'+duplicate+'\n')
        for verb in (':load', ':debugfile'):
            result = script(lang, f'{verb} {path}\n')
            assert '12345' not in result.stdout and 'first on line 2' in result.stderr, result
            assert ':3: Duplicate declaration zero' in result.stderr, result
        path.write_text(zero+'\n'+declaration+'\nanswer * 2\n')
        correction = declaration.replace('zero', '2')
        for wrong in ['42', correction.replace('answer', 'other'), 'answer == 21']:
            result = script(lang, f':load {path}\n:retry {wrong}\n:pending\n:retry {correction}\n:resume\n')
            assert 'leave answer unchanged' in result.stderr, result
            assert 'Pending' in result.stdout and result.stdout.endswith('42\n'), result
        for target in ('desktop', 'sim'):
            result = script(lang, f':load {path}\n:retry\n:retry {correction}\n:resume\nanswer\n',
                            '--target', target)
            assert result.stderr.count('Division by zero') == 2, result
            assert result.stdout.endswith('42\n21\n'), result

        session = repl.Session(lang)
        try:
            runtime = declaration.replace('zero', '(zero + 0)')
            typo = declaration.replace('zero', 'misspelled')
            for cmd in (':load '+str(path), ':retry '+runtime, ':retry '+typo, ':retry'):
                try:
                    session.command(cmd)
                    assert False, cmd
                except repl.SessionError:
                    pass
            assert session.file_fault[1] == runtime
            assert session.file_edit[0] == typo and 'misspelled' in session.file_edit[1]
            assert session.file_original == declaration
            assert typo in session.command(':pending')
        finally:
            session.close()

        path.write_text(declaration.replace('zero', 'misspelled')+'\nanswer * 2\n')
        for wrong in ('42', correction.replace('answer', 'other')):
            result = script(lang, f':load {path}\n:retry {wrong}\n:pending\n:retry {correction}\n:resume\n')
            assert 'needs to declare answer' in result.stderr and 'Pending' in result.stdout, result
            assert result.stdout.count('Correction accepted.') == 1 and result.stdout.endswith('42\n'), result

        path.write_text('missing_name\n12345\n')
        session = repl.Session(lang)
        try:
            for command in (':load '+str(path), ':retry typo_one', ':retry typo_two'):
                try:
                    session.command(command)
                    assert False
                except repl.SessionError:
                    pass
            assert 'typo_two' in session.command(':pending')
            assert 'missing_name [rejected, pending]' in session.command(':history')
            session.command(':retry 42')
            assert session.command(':resume').strip() == '12345'
            history = session.command(':history')
            assert history.index('missing_name') < history.index('typo_one') < history.index('typo_two') < history.index('1  42')
            assert session.command(':history typo').count('[rejected, retry]') == 2
            assert 'typo' not in session.export() and len(session.journal.cells) == 2
        finally:
            session.close()

        for failed in ('1 / 0', 'missing_name'):
            path.write_text(failed+'\n')
            for command, state in [(':skip','skipped'), (':discard','discarded'), (':retry 42','replaced')]:
                result = script(lang, f':load {path}\n{command}\n:history\n')
                assert state+']' in result.stdout and failed in result.stdout, result
                if command == ':retry 42':
                    assert 'File complete.' in result.stdout, result
                if command == ':discard':
                    assert 'No remaining submissions. Session preserved.' in result.stdout, result
                    assert 'Discarded 0' not in result.stdout, result

if case.startswith('diagnostic-'):
    _, language, kind = case.split('-')
    c = language == 'c'
    if kind == 'single':
        lines = ('int x = 0;\nprint(x);\nx\n' if c else 'DIM x = 0\nPRINT missing\nx\n')
        result = script(language, lines)
        reason = "Unknown identifier 'print'" if c else "undefined variable 'missing'"
        assert result.stderr == 'Error: ' + reason + '\n', result
        assert result.returncode and result.stdout == '0\n', result
    elif kind == 'multi':
        lines = ('#include <hal/board.h>\nint x=1;\nint f(int x) {\n\n    print(x);\n    return x;\n}\n'
                 if c else 'DIM x = 1\nIF x THEN\n\n    PRINT missing\nEND IF\n')
        result = script(language, lines)
        snippet = '    print(x);\n    ^^^^^' if c else '    PRINT missing\n          ^^^^^^^'
        assert result.returncode and 'on line 3\n' + snippet in result.stderr, result
        assert 'replcell' not in result.stderr and 'cvm-repl-' not in result.stderr, result
    elif kind == 'load':
        import tempfile
        with tempfile.TemporaryDirectory() as directory:
            ext = 'c' if c else 'bas'
            path = Path(directory)/('bad input.'+ext)
            path.write_bytes(Path(__file__).with_name('diagnostic.'+ext).read_bytes())
            result = script(language, f':load {path}\nx\n')
            assert result.returncode and result.stdout == '0\n0\n', result
            assert result.stderr.startswith(f'Error: {path}:{6 if c else 5}: '), result
            assert 'replcell' not in result.stderr and '^^^^^' in result.stderr, result
    elif kind == 'syntax':
        lines = ('int f(){\n  @\n}\nint g(){\n  int x = ;\n  int y = ;\n}\n'
                 if c else 'FUNCTION bad(x)\n  PRINT (\nEND FUNCTION\n')
        result = script(language, lines)
        assert result.returncode and 'on line 2' in result.stderr, result
        assert 'replcell' not in result.stderr and 'on line 4' not in result.stderr, result
        if c:
            missing = script('c', '#include <absent_header.h>\n21*2\n')
            assert missing.stderr == 'Error: absent_header.h\n' and missing.stdout == '42\n', missing
            assert 'on line 2\n  @\n  ^' in result.stderr and 'on line 3' in result.stderr, result

if case.startswith('readback-'):
    lang = case[9:]
    c = lang == 'c'
    toggle = 'gpio_toggle(CVM_LED_GREEN);' if c else 'GPIO_TOGGLE LED_GREEN'
    read = 'gpio_get(CVM_LED_GREEN)' if c else 'PRINT GPIO_GET(LED_GREEN)'
    lines = ['#include <hal/board.h>'] if c else []
    result = script(lang, '\n'.join(lines + [read, toggle, read, read, toggle, read, ':board']),
                    '--target', 'sim')
    assert not result.returncode and result.stdout == '0\n1\n1\n0\nGP25 LOW time=0 ms writes=2\n', result

if case == 'draft':
    result = script('c', 'int next(int n)\n:help\n{\nreturn n+1;\n}\nnext(41)\n')
    assert not result.returncode and result.stdout.endswith('42\n'), result
    result = script('basic', 'FUNCTION inc(n)\n:help\nRETURN n+1\nEND FUNCTION\ninc(41)\n')
    assert not result.returncode and result.stdout.endswith('42\n'), result

if case == 'values':
    import tempfile
    import subprocess
    with tempfile.TemporaryDirectory() as folder:
        path = Path(folder)/'numeric.c'
        result = script('c', f'double x=1.5;\nx+1.2\nx++\nx\n4294967295u\n-3\n:export {path}\n')
        expected = '2.7\n1.5\n2.5\n4294967295\n-3\n'
        assert not result.returncode and result.stdout.startswith(expected), result
        image = path.with_suffix('.cvm')
        subprocess.run([tools/'cvmcc', path, '-lguest', '-o', image], check=True)
        assert subprocess.check_output([tools/'cvm', image], text=True) == expected

if case == 'faults':
    for lang in ('basic', 'c'):
        result = script(lang, '1/0\n:details\n42\n')
        assert result.stderr == 'Error: Division by zero\n' and result.returncode, result
        assert 'trapped app=' in result.stdout and result.stdout.endswith('42\n'), result

if case == 'definition':
    result = script('basic', 'FUNCTION inc(n)\nRETURN n+1\nEND FUNCTION\n'*2+'inc(41)\n')
    assert 'in submission 1:1' in result.stderr and 'replcell' not in result.stderr, result
    assert result.stdout == '42\n', result

if case in ('integer-c', 'integer-basic'):
    # Exercise the actual compiler, VM and paused command dispatcher.
    language = case.split('-')[1]
    expressions = [
        '0', '2147483647', '2147483648', '4294967295', '2147483648 > 0',
        '21 + 2147483647', '-2147483648 / -1', '7 / -3', '-7 / 3',
        '(2147483647 + 1) < 0', '65536 * 65536', '3 + 4 * 2'
    ]
    if language == 'c':
        expressions += ['0xffffffff', '077', '0X80000000UL', '3L', '-1L',
                        '1U << 31', '-1 >> 1', '-1 < 1u', '-7 % 3',
                        '4294967295 >> 31', '0xffffffff + 2', '1 || 0']
    else:
        expressions += ['-7 MOD 3', '2 AND 1', 'NOT 2 = 2', '1 XOR 2']
    session = repl.Session(language)
    try:
        session.line(':debug')
        session.line('42')
        assert session.paused
        inspected = [session.line(expr) for expr in expressions]
        assert session.line(':continue').strip() == '42'
        for expr, observed in zip(expressions, inspected):
            actual = session.line(expr)
            assert observed == actual, (language, expr, observed, actual)
    finally:
        session.close()

if case.startswith('globals-'):
    from studio_monitor_client import MonitorError
    language = case.split('-')[1]
    for target in ('desktop', 'sim'):
        session = repl.Session(language, target)
        try:
            session.line('int foo = 21;' if language == 'c' else 'DIM foo = 21')
            assert session.retained_value('foo') == 21
            assert session.line(':vars').splitlines()[1].split() == ['foo', 'int' if language == 'c' else 'INTEGER', '21']
            assert len(session.journal.cells) == 1
            session.retained_words = False
            assert session.retained_value('foo') is None
            assert 'unavailable' in session.line(':vars')
            session.retained_words = True
            for offset in (0, 15, 17, session.prefix, 4294967295):
                try:
                    session.peer.request('GVALUE', offset)
                    assert False, offset
                except MonitorError:
                    pass
            session.line(':debug')
            session.line('foo*2')
            try:
                session.peer.request('GVALUE', 16)
                assert False
            except MonitorError:
                pass
            assert 'Globals\nfoo = 21' in session.line(':locals'), session.globals
            assert 'foo' not in session.frame_summary()
            assert session.line('foo * 2').strip() == '42'
            assert session.line(':hex foo').strip() == '0x00000015'
            invalid = [('fooo', "Did you mean 'foo'"), (':hex zzz', 'Unknown name'),
                       ('foo()', 'calling a function'), ('foo;;', 'semicolon')]
            if language == 'c':
                assert session.line('foo * 2;').strip() == '42'
                assert session.line(':hex foo;').strip() == '0x00000015'
                invalid.append(('foo = 5;', '=='))
            else:
                assert session.line('FOO = 21').strip() == '1'
                invalid.append(('foo;', 'semicolon'))
            for expression, message in invalid:
                try:
                    session.line(expression)
                    assert False, expression
                except repl.SessionError as exc:
                    assert message in str(exc), exc
            assert session.line('foo').strip() == '21'
            for offset in (0, 15, 17, session.prefix, 4294967295):
                try:
                    session.peer.request('GWORD', offset)
                    assert False, offset
                except MonitorError:
                    pass
            session.global_words = False
            assert 'GWORD1' in session.line(':locals')
            for query in ('foo', 'foo*2', ':hex foo'):
                try:
                    session.line(query)
                    assert False, query
                except repl.SessionError as error:
                    assert 'GWORD1' in str(error) and 'Continue' in str(error), error
            session.global_words = True
            session.line(':continue')
            try:
                session.peer.request('GWORD', 16)
                assert False
            except MonitorError:
                pass
        finally:
            session.close()
