"""Install untrusted local descriptions as data in a disposable user store."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[1]
case = sys.argv[1]
with tempfile.TemporaryDirectory(prefix='package tests ') as tmp:
    folder = Path(tmp)/'board'
    folder.mkdir()
    store = Path(tmp)/'store'
    output = Path(tmp)/'copy'
    meta = dict(schema=1, kind='board', id='sample', name='Sample board', version='1.0.0')
    project = dict(schema=1, board='sim-f446re', source='led.c', devices={}, pins=[],
                   requires=['CVM_GPIO_TOGGLE'], trace=None, build={'libraries': ['peripherals']})
    (folder/'led.c').write_bytes((root/'examples/simulation/led.c').read_bytes())

    def run(*args, ok=True):
        p = subprocess.run([sys.executable, root/'bin/cvmpack', '--store', store, *args],
                           capture_output=True, text=True, timeout=10)
        assert (p.returncode == 0) == ok and 'Traceback' not in p.stderr, p
        return p.stdout

    if case == 'traversal':
        meta['id'] = '../escape'
    elif case == 'hook':
        meta['install'] = 'invalid'
    elif case == 'extra':
        (folder/'local.txt').write_text('private')
    elif case == 'symlink':
        (folder/'led.c').unlink()
        (folder/'led.c').symlink_to(root/'examples/simulation/led.c')
    elif case == 'unknown':
        project['board'] = 'sim-unsupported'
    elif case == 'paths':
        project['build'] = {'includes': ['..']}
    (folder/'package.json').write_text(json.dumps(meta))
    (folder/'project.json').write_text(json.dumps(project))
    if case == 'install':
        run('install', folder)
        assert 'sample 1.0.0 board Sample board' in run('list')
        run('install', folder, ok=False)
        run('new', 'sample', output)
        run('new', 'sample', output, ok=False)
        assert {f.name for f in output.iterdir()} == {'led.c', 'project.json'}
        assert subprocess.check_output([sys.executable, root/'bin/cvmlab', 'run',
                                        output/'project.json'], text=True).strip() == 'LED on'
        (output/'led.c').write_text('changed')
        assert (store/'sample/led.c').read_bytes() == (folder/'led.c').read_bytes()
    else:
        run('install', folder, ok=False)
        assert not store.exists() and not (Path(tmp)/'escape').exists()
