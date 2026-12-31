"""Compile independent VM guests and compare every simulated SSD1306 pixel."""
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
BIN = ROOT/'bin'
HERE = Path(__file__).parent
sys.path.insert(0, str(BIN))


def guest(folder, case, address=61):
    image = folder/'test.cvm'
    frame = folder/'test.pbm'
    source = HERE/(case+'.c')
    args = [BIN/'cvmcc', '-o', image]
    if case == 'pages':
        args += [source, ROOT/'libraries/ssd1306/graphics.c']
    else:
        args += [source, '-lperipherals']
    subprocess.run(args, check=True)
    subprocess.run([BIN/'cvm', '--target', 'sim-pico2', '--ssd1306='+hex(address),
                    '--capture', frame, image], check=True)
    data = frame.read_bytes()
    assert data.startswith(b'P4\n128 64\n') and len(data) == 1034
    return {(x, y) for y in range(64) for x in range(128)
            if data[10+16*y+x//8] & (128 >> (x % 8))}


def check(case, folder):
    if case.startswith('motion_'):
        from studio_session import Session, create
        stem = case.split('_')[1]
        frames = []
        for prefix in ('', 'basic-'):
            path = create(prefix + stem, folder/(prefix + stem))
            source = path.parent/(stem + ('.bas' if prefix else '.c'))
            original = source.read_text()
            sequence = []
            for count in (1, 4, 7):
                text = original.replace('frame < 7', 'frame < ' + str(count))
                text = text.replace('frame = 0 TO 6', 'frame = 0 TO ' + str(count - 1))
                source.write_text(text)
                session = Session(path)
                assert session.execute('run') == 'Guest exit 0', (session.build, session.console, session.runtime)
                assert not session.console and any(session.pixels)
                sequence.append(bytes(session.pixels))
            assert len(set(sequence)) == 3
            frames.append(sequence)
        assert frames[0] == frames[1]
        return
    if case.startswith('pending_'):
        from studio_session import Session, create
        basic = case.endswith('bas')
        path = create('basic-graphics' if basic else 'graphics', folder/'guest')
        source, = path.parent.glob('*.bas' if basic else '*.c')
        show = 'GFX_SHOW()' if basic else 'gfx_show()'
        saved = source.read_text()
        source.write_text(saved.replace(show, '0'))
        session = Session(path)
        assert session.execute('run') == 'Guest exit 0', session.build
        assert 'unsent changes' in session.console, session.console
        assert not any(session.pixels)
        source.write_text(saved)
        session = Session(path)
        assert session.execute('run') == 'Guest exit 0' and not session.console
        return
    if case.startswith('errors_'):
        image = folder/'errors.cvm'
        source = HERE/('errors.'+case.split('_')[1])
        subprocess.run([BIN/'cvmcc', source, '-lperipherals', '-lguest', '-o', image], check=True)
        lines = subprocess.check_output([BIN/'cvm', image], text=True).splitlines()
        assert [s.split('.')[0] for s in lines] == [
            'OK', 'OLED unavailable', 'OLED not responding', 'OLED request rejected',
            'OLED timeout', 'Invalid OLED drawing or argument', 'Unknown OLED status'], lines
        return
    if case.startswith('address_'):
        import json
        from studio_session import Session, create
        sys.path.append(str(ROOT/"src"))
        import studio_build
        studio_build.BIN = BIN
        path = create(case[8:], folder/'example')
        data = json.loads(path.read_text())
        data['oled_address'] = 60
        path.write_text(json.dumps(data))
        session = Session(path)
        assert session.execute('run') == 'Guest exit 0', session.build
        assert '--ssd1306=0x3c' in session.plan.options and any(session.pixels)
        if case.endswith('basic-graphics'):
            # Check the Windows bridge as well as the shell driver.
            source = folder/'address.bas'
            source.write_text('PRINT CVM_OLED_ADDRESS\n')
            for flag, value in [([], 60), (['-DCVM_OLED_ADDRESS=0x3d'], 61)]:
                obj = folder/'address.cvo'
                obj.write_bytes(studio_build.compile_unit(source, flag, folder, False))
                image = folder/'address.cvm'
                subprocess.run([BIN/'cvmcc', obj, '-lguest', '-o', image], check=True)
                assert subprocess.check_output([BIN/'cvm', image]).strip() == str(value).encode()
            p = subprocess.run([BIN/'cvmcc', '-DCVM_OLED_ADDRESS=62', '-c', source,
                                '-o', obj], capture_output=True)
            assert p.returncode and b'CVM_OLED_ADDRESS' in p.stderr
        return
    if case.startswith('failure_'):
        from studio_session import Session, create
        _, example, fault = case.split('_')
        path = create(example, folder/example)
        source, = list(path.parent.glob('*.bas' if example.startswith('basic') else '*.c'))
        text = source.read_text()
        if fault == 'address':
            text = text.replace('gfx_begin(CVM_OLED_ADDRESS)', 'gfx_begin(60)').replace(
                'GFX_BEGIN(CVM_OLED_ADDRESS)', 'GFX_BEGIN(60)')
            code, message = 2, 'I2C address'
        else:
            text = text.replace('2, GFX_ON', '9, GFX_ON')
            code, message = 5, 'scale (1-8)'
        assert text != source.read_text()
        source.write_text(text)
        session = Session(path)
        assert session.execute('run') == 'Guest exit ' + str(code), (session.console, session.build)
        assert message in session.console, session.console
        if fault == "address":
            assert ("oled_idle", "1") in session.snapshot
        return
    if case in ('graphics', 'readout'):
        from studio_session import Session, create
        studio = Session(create(case, folder/case))
        assert studio.execute('run') == 'Guest exit 0', studio.build
        assert not studio.console and not studio.runtime
        assert '--ssd1306=0x3d' in studio.plan.options
        assert studio.pixels and '#' in studio.display
        other = Session(create('basic-'+case, folder/'basic'))
        assert other.execute('run') == 'Guest exit 0', other.build
        assert not other.console and other.pixels == studio.pixels
        return
    if case == 'editor':
        from studio_basic import required_devices, completions, SIGNATURES
        from studio_session import Buffer
        buf = Buffer(ROOT/'examples/simulation/graphics.bas')
        assert required_devices([buf]) == {'ssd1306'}
        assert 'GFX_BITMAP' in completions([buf], 'gfx_bit')
        assert 'scale' in SIGNATURES['GFX_TEXT']
        buf.text = 'REM GFX_BEGIN(61)\nPRINT "GFX_TEXT("'
        assert not required_devices([buf])
        return
    if case.startswith('bad_'):
        p = subprocess.run([BIN/'cvmcc', '-c', HERE/(case+'.bas'), '-o', folder/'bad.cvo'],
                           text=True, capture_output=True)
        assert p.returncode and 'graphics ' + case[4:] in p.stderr, p.stderr
        return
    if case.startswith('repl_'):
        lang = case[5:]
        script = (HERE/(case+'.txt')).read_text()
        p = subprocess.run([sys.executable, BIN/'cvmrepl', '-l', lang, '--target', 'sim'],
                           input=script, text=True, capture_output=True, check=True)
        assert p.stdout.splitlines() == ['0']*5 and not p.stderr, (p.stdout, p.stderr)
        return
    pixels = guest(folder, case, 60 if case == 'alternate' else 61)
    expected = set()
    if case == 'pixel':
        expected = {(0, 0), (127, 63), (11, 8)}
    elif case == 'line':
        expected = {(3, y) for y in range(5)} | {(x, x) for x in range(9)}
    elif case == 'rect':
        expected = {(2, 4), (2, 5), (2, 6), (1, 6), (0, 6), (127, 63)}
    elif case == 'fill':
        expected = {(x, y) for x in range(124, 128) for y in range(60, 64)} - {(126, 61)}
    elif case == 'circle':
        expected = {(4, 4), (6, 4), (5, 3), (5, 5), (0, 0)}
    elif case == 'disk':
        expected = {(x,y) for x in range(3) for y in range(3) if x+y < 4}
    elif case == 'bitmap':
        expected = {(0, 7), (8, 7), (1, 8), (7, 8)}
    elif case == 'text':
        expected = {(x, y) for x in (4, 5) for y in range(6, 20) if y not in (16, 17)}
    elif case == 'small':
        expected = {(x, y) for x in (0, 2) for y in range(1, 5)} | {(1, 0), (1, 2)}
    elif case == 'alternate':
        expected = {(4, 5)}
    else:
        assert case in ('pages', 'invalid', 'clear', 'defer')
    assert pixels == expected, (pixels - expected, expected - pixels)


with tempfile.TemporaryDirectory() as tmp:
    check(sys.argv[1], Path(tmp))
