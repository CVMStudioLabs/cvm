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
