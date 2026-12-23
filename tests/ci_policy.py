"""CI routing tests run locally and in every full host job."""
import itertools
from pathlib import Path
import sys
from unittest.mock import patch

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root/'scripts'))
from ci_policy import packages, passed, select

case = sys.argv[1]
if case == 'paths':
    assert not packages(['docs/basic.md', 'src/basic/emit.h', 'tests/basic/pico.bas'])
    for path in ('CMakeLists.txt', 'docs/notices.md', 'src/studio_job.py', 'scripts/ci',
                 'platform/pico2/main.c', 'include/cvm_version.h', '.github/workflows/cvm.yml',
                 'unknown', 'tests/studio/desktop.py'):
        assert packages(['README.md'] * 501 + [path])
    assert packages([])
elif case == 'events':
    with patch('subprocess.check_output', return_value=b'docs/basic.md\0') as diff:
        assert select('push', '', '') and select('workflow_dispatch', '', '')
        diff.assert_not_called()
        assert not select('pull_request', 'base', 'head')
        assert '--no-renames' in diff.call_args.args[0] and 'base...head' in diff.call_args.args[0]
        diff.return_value = b'src/studio.py\0docs/basic.md\0'
        assert select('pull_request', 'base', 'head')
elif case == 'gate':
    ok = ('success',) * 3
    for states in itertools.product(('success', 'cancelled', 'skipped', 'failure'), repeat=5):
        for flag in ('true', 'false', ''):
            result = passed(*states[:3], flag, *states[3:])
            assert result == ((flag, states) in [('true', ok + ('success',)*2),
                                                 ('false', ok + ('skipped',)*2)])
elif case == 'workflow':
    main = (root/'.github/workflows/cvm.yml').read_text()
    desktop = (root/'.github/workflows/packages.yml').read_text()
    for key in ['tags: ["v*"]', 'if: always()', 'needs: [assemble, gate]',
                'github.event.pull_request.number || github.run_id', 'cancel-in-progress:',
                'needs: [plan, test, pico2, desktop, assemble]', 'name: CVM merge gate',
                'uses: ./.github/workflows/packages.yml']:
        assert key in main, key
    assert 'branches: [master]' not in main and 'on: workflow_call' in desktop
    assert 'contents: write' not in desktop and main.count('contents: write') == 1
    assert all(os in desktop for os in ('macos-26', 'ubuntu-24.04', 'windows-latest'))
else:
    raise ValueError(case)
