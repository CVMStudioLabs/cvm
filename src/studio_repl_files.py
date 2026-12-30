"""Source-only Interactive sessions. Never persist a USB port or VM memory."""
import json
from pathlib import Path
import tempfile

LIMIT = 1024 * 1024


def save_text(path, text):
    """Finish writing beside the destination before replacing a confirmed file."""
    dest = Path(path)
    with tempfile.NamedTemporaryFile(dir=dest.parent, delete=False) as out:
        temp = Path(out.name)
        try:
            out.write(text.encode('utf-8'))
            out.close()
            temp.replace(dest)
        finally:
            temp.unlink(missing_ok=True)


def encode(language, cells, draft, unsent, faults=(), held=None):
    data = dict(format='CVMREPL1', language=language, cells=cells, draft=draft, input=unsent)
    if faults or held:
        data.update(format="CVMREPL2", faults=list(faults), held=held or {})
    if any(isinstance(reason, dict) for rows in (held or {}).values() for _, reason in rows):
        data['format'] = 'CVMREPL3'
    text = json.dumps(data, indent=2, ensure_ascii=False) + '\n'
    if len(text.encode('utf-8')) > LIMIT:
        raise ValueError('Session exceeds 1 MiB. Save the transcript instead.')
    return text


def read_session(path):
    """Validate the entire source envelope before replacing a live session."""
    with Path(path).open('rb') as stream:
        raw = stream.read(LIMIT + 1)
    if len(raw) > LIMIT:
        raise ValueError('Session exceeds 1 MiB')
    data = json.loads(raw.decode('utf-8'))
    if not (isinstance(data, dict) and data.get('format') in ('CVMREPL1', 'CVMREPL2', 'CVMREPL3') and
            data.get('language') in ('BASIC', 'C') and isinstance(data.get('input'), str)):
        raise ValueError('Expected a Studio .cvmrepl session')
    for key in ('cells', 'draft'):
        items = data.get(key)
        if not isinstance(items, list) or any(
                not isinstance(item, str) or item.lstrip().startswith(':') for item in items):
            raise ValueError('Session contains invalid source or prompt commands')
    faults, held = data.get('faults', []), data.get('held', {})
    size = len(data['cells'])
    if not isinstance(faults, list) or any(type(n) is not int or not 1 <= n <= size for n in faults):
        raise ValueError('Invalid fault positions')
    if not isinstance(held, dict):
        raise ValueError('Invalid inactive submissions')
    inactive = []
    for key, entries in held.items():
        if not key.isdecimal() or str(int(key)) != key or int(key) > size or not isinstance(entries, list):
            raise ValueError('Invalid inactive position')
        for row in entries:
            if (not isinstance(row, list) or len(row) != 2 or not isinstance(row[0], str)
                    or row[0].lstrip().startswith(':')):
                raise ValueError('Invalid inactive source')
            reason = row[1]
            if isinstance(reason, dict):
                if (data['format'] != 'CVMREPL3' or set(reason) != {'original', 'diagnostic'}
                        or not all(isinstance(v, str) for v in reason.values())
                        or reason['original'].lstrip().startswith(':')):
                    raise ValueError('Invalid saved correction')
                inactive.extend(reason.values())
            elif reason not in ('skipped', 'unfinished or faulted', 'unsubmitted', 'rejected', 'uncertain'):
                raise ValueError('Invalid inactive reason')
            inactive.append(row[0])
    for item in [*inactive, data['input'], *data['cells'], *data['draft']]:
        item.encode('utf-8')
        if '\0' in item:
            raise ValueError('Invalid character in session')
    return data


def review_rows(cells, faults, held):
    """Interleave inactive source without changing live VM submission numbers."""
    rows = []
    for i in range(len(cells)+1):
        for text, reason in held.get(str(i), []):
            rows.append((text, reason))
        if i < len(cells):
            rows.append((cells[i], 'unfinished or faulted' if i+1 in faults else ''))
    return rows


def partition(rows):
    cells, held = [], {}
    for text, reason in rows:
        if reason:
            held.setdefault(str(len(cells)), []).append([text, reason])
        else:
            cells.append(text)
    return cells, held
