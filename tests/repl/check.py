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
