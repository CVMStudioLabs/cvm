"""Run one disposable multi-file Desktop VM project per case."""
from pathlib import Path
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT/'bin'))
from studio_session import Session, create


def run(session, data=b'', code=0):
    result = session.execute('run', input_data=data)
    assert result == 'Guest exit %d' % code, (result, session.build, session.runtime)
    assert not session.issues, session.build
    return session.console


def check(name, case, folder):
    path = create(name, folder)
    session = Session(path)
    assert session.plan.desktop and session.plan.build_type == 'Debug'
    assert len(session.plan.sources) >= 2 and session.plan.headers
    assert set(folder.iterdir()) == {path, *session.plan.sources, *session.plan.headers}

    if case in ('Debug', 'Release'):
        session.configure(case, 'vm')
        output = run(Session(path))
        if name == 'resistor':
            assert '4700 ohms: yellow violet red gold' in output
        elif name == 'parts':
            rows = [line.split() for line in output.splitlines()[2:]]
            assert rows == [['Cable', '3', '$4.50'], ['Pico', '2', '2', '$10.00'],
                            ['SSD1306', '1', '$19.95'], ['TMP102', '3', '$14.85'],
                            ['Total:', '$49.30']], rows
        else:
            assert output.endswith('Shortest route: 21 steps\n') and output.count('.') == 20
    elif case == 'input':
        output = run(session, b'10\n99000000\n101\n12ohms\n' + b'1'*80 + b'\n220')
        assert '10 ohms: brown black black gold' in output
        assert '99000000 ohms: white white blue gold' in output
        assert 'two significant digits' in output and 'whole number' in output
        assert 'Input line too long.' in output
        assert output.endswith('220 ohms: red red brown gold\n')
    elif case == 'stock':
        main = session.buffers[0]
        main.text = main.text.replace('#define KITS 4', '#define KITS 1')
        assert run(session).endswith('Total: $0.00\n')
    elif case == 'blocked':
        main = session.buffers[0]
        main.text = main.text.replace('#S    #', '#S#   #')
        assert run(session, code=1).endswith('No route.\n')
    elif case == 'invalid':
        main = session.buffers[0]
        main.text = main.text.replace('#S    #', '#SS   #')
        assert 'Use one S' in run(session, code=2)
    else:
        raise AssertionError(case)


with tempfile.TemporaryDirectory() as tmp:
    check(sys.argv[1], sys.argv[2], Path(tmp).resolve()/'project with spaces')
