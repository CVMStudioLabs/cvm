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
