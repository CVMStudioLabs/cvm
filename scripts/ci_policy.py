"""Select expensive jobs from the complete PR diff and verify required results."""
import os
import subprocess
import sys


def packages(paths):
    """Only explicitly known low-risk paths may omit desktop bundles."""
    if not paths:
        return True
    for path in paths:
        if path.startswith(('benchmarks/', 'tests/basic/', 'tests/unit/', 'tests/debug/')):
            continue
        if path.startswith('docs/') and path.endswith('.md') and path != 'docs/notices.md':
            continue
        if path in ('README.md', '.gitignore'):
            continue
        # Portable front-end changes are covered by the compiler matrix.
        if path.startswith('src/basic/') and path.endswith('.h'):
            continue
        if path in ('src/basic.c', 'src/scan.c', 'src/parse.c', 'src/gen.c', 'src/pp.c'):
            continue
        return True
    return False


def select(event, base, head):
    if event != 'pull_request':
        return True
    # Include both sides of moves, even for very large pull requests.
    names = subprocess.check_output(['git', 'diff', '--no-renames', '--name-only',
                                     '-z', base + '...' + head, '--'])
    return packages([os.fsdecode(p) for p in names.split(b'\0') if p])


def passed(plan, tests, firmware, selected, desktop, assembly):
    if (plan, tests, firmware) != ('success',) * 3:
        return False
    expected = {'true': 'success', 'false': 'skipped'}.get(selected)
    return expected is not None and desktop == assembly == expected


if __name__ == '__main__':
    if sys.argv[1] == 'plan':
        print('packages=' + str(select(*sys.argv[2:])).lower())
    elif sys.argv[1] == 'gate':
        print('plan, tests, firmware, packages selected, desktop, assembly:', *sys.argv[2:])
        sys.exit(0 if passed(*sys.argv[2:]) else 1)
    else:
        sys.exit('expected plan or gate')
