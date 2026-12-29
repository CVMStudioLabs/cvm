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


def encode(language, cells, draft, unsent):
    data = dict(format='CVMREPL1', language=language, cells=cells, draft=draft, input=unsent)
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
    if not (isinstance(data, dict) and data.get('format') == 'CVMREPL1' and
            data.get('language') in ('BASIC', 'C') and isinstance(data.get('input'), str)):
        raise ValueError('Expected a Studio .cvmrepl session')
    for key in ('cells', 'draft'):
        items = data.get(key)
        if not isinstance(items, list) or any(
                not isinstance(item, str) or item.lstrip().startswith(':') for item in items):
            raise ValueError('Session contains invalid source or prompt commands')
    for item in [data['input'], *data['cells'], *data['draft']]:
        item.encode('utf-8')
        if '\0' in item:
            raise ValueError('Invalid character in session')
    return data
