"""Incremental Studio sessions. A cell is one independently compiled input."""
from dataclasses import dataclass, field


class SessionError(Exception):
    """An input or target rejected an operation."""


@dataclass
class Journal:
    """Track committed submissions independently of the editor's draft."""
    language: str
    target: str = 'desktop'
    cells: list = field(default_factory=list)
    draft: list = field(default_factory=list)

    def __post_init__(self):
        if self.language not in ('basic', 'c') or self.target not in ('desktop', 'sim', 'usb'):
            raise SessionError('Unknown language or target')

    def feed(self, line, incomplete):
        self.draft.append(line)
        text = '\n'.join(self.draft)
        if incomplete(text):
            return None
        self.draft.clear()
        return text

    def commit(self, text):
        self.cells.append(text)


import argparse
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import time

from studio_monitor_client import Client, MonitorError
from studio_sdk import locate
import studio_repl_c


def basic_pending(text):
    depth = 0
    for line in text.splitlines():
        line = re.sub(r'"(?:[^"]|"")*"|\'.*', '', line).strip().lower()
        if re.match(r'^(function|sub|for|while|do|select)\b|^if\b.*\bthen$', line):
            depth += 1
        elif re.match(r'^(end\s+(function|sub|if|select|while)|next|wend|loop)\b', line):
            depth -= 1
    return depth > 0


class Session:
    """Compile one new unit per submission. Never execute the journal."""

    def __init__(self, language='basic', target='desktop'):
        self.journal = Journal(language, target)
        root, self.sdk = locate()
        self.tools, self.lib = root/'bin', root/'lib'
        self.temp = tempfile.TemporaryDirectory(prefix='cvm-repl-')
        self.path = Path(self.temp.name)
        self.peer = Client(self.tools, self.path/'volatile', desktop=target == 'desktop')
        self.prefix = 0
        self.names = {}
        self.previous = []
        self.broken = False

    def close(self):
        self.peer.close()
        self.temp.cleanup()

    def stage(self, name, *args, data=b''):
        p = subprocess.run([self.tools/name, *args], input=data, capture_output=True,
                           timeout=15, creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
        if p.returncode:
            raise SessionError(p.stderr.decode(errors='replace').strip() or name + ' failed')
        return p.stdout

    def basic(self, text, entry, names):
        """Promote only prompt-level integers, keeping routine locals local."""
        declaration = re.fullmatch(r'(?i)(?:dim|global)\s+(\w+)(?:\s+as\s+integer)?(?:\s*=\s*(.+))?', text)
        assignment = re.match(r'(?i)^(?:let\s+)?([a-z_]\w*)\s*=', text)
        definition = re.match(r'(?i)^(function|sub)\s+(\w+)', text)
        count = sum(v == 'INTEGER' for v in names.values())
        body, routine = text, ''
        if declaration:
            name = declaration[1].lower()
            if name in names:
                raise SessionError('Duplicate declaration ' + name)
            names[name] = 'INTEGER'
            body = name + ' = ' + (declaration[2] or '0')
        elif definition:
            names[definition[2].lower()] = definition[1].upper()
            routine, body = text, ''
        elif assignment:
            names.setdefault(assignment[1].lower(), 'INTEGER')
        elif re.match(r'(?i)^(dim|global)\b', text):
            raise SessionError('Persistent BASIC variables require INTEGER')
        elif not re.match(r"(?i)^(print|call|if|for|while|do|select|rem|input|delay_ms|gpio_toggle)\b|^'", text):
            body = 'PRINT ' + text
        header = ''.join(f'GLOBAL {n}\n' for n, t in names.items() if t == 'INTEGER')
        source = self.path/(entry+'.bas')
        source.write_text(f'{header}{routine}\nSUB {entry}()\n{body}\nEND SUB\n', encoding='utf-8')
        return self.stage('cvmbasic', '-g', '--session-globals', str(count), source.as_posix())

    def submit(self, text):
        text = text.strip()
        if not text:
            return ''
        if self.broken:
            raise SessionError('Session interrupted. Reset before continuing.')
        names = self.names.copy()
        entry = 'replcell' + str(len(self.journal.cells)+1)
        if self.journal.language == 'basic':
            obj = self.basic(text, entry, names)
        else:
            try:
                obj = studio_repl_c.compile_cell(self, text, entry, names)
            except ValueError as exc:
                raise SessionError(str(exc)) from exc
        unit = self.path/'cell.cvo'
        unit.write_bytes(obj)
        candidate = self.path/(entry+'.cvr')
        libraries = [self.lib/('lib'+lib+'.cva') for lib in ('guest', 'fixed', 'm', 'peripherals')]
        image = self.stage('cvmld', '--session', entry, candidate, '-g', self.path/(entry+'.cvmd'),
                           *self.previous, unit, *(p for p in libraries if p.exists()))
        if len(image) > 131072:
            raise SessionError('Session image full. Export and reset.')
        try:
            self.peer.upload(image, ram=True, cell=self.prefix)
        except MonitorError:
            self.broken = self.peer.closed
            raise
        self.names = names
        self.journal.commit(text)
        self.prefix = int.from_bytes(image[8:12], 'little')
        if self.previous:
            self.previous[0].unlink()
        self.previous = [candidate]
        return self.finish()

    def finish(self):
        end = time.monotonic() + 5
        output = bytearray()
        while True:
            status = self.peer.request('STATUS')
            if 'pending=0 ' not in status:
                output.extend(self.peer.read())
            elif not status.startswith('running'):
                break
            if time.monotonic() > end or len(output) > 65536:
                self.broken = True
                if status.startswith('running'):
                    self.peer.request('STOP')
                raise SessionError('Execution limit reached. Reset the session.')
        result = output.decode(errors='replace')
        if not status.startswith('halted') or 'dropped=0 ' not in status:
            raise SessionError(result + status)
        return result

    def line(self, line):
        if line.strip() == ':cancel':
            self.journal.draft.clear()
            return ''
        text = self.journal.feed(line, basic_pending if self.journal.language == 'basic'
                                 else studio_repl_c.pending)
        return self.submit(text) if text is not None else ''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--language', '-l', choices=['basic', 'c'], default='basic')
    options = parser.parse_args()
    session = Session(options.language)
    failed = False
    try:
        while True:
            try:
                prompt = '... ' if session.journal.draft else '>>> '
                line = input(prompt if sys.stdin.isatty() else '')
                if line.strip() == ':quit':
                    break
                print(session.line(line), end='', flush=True)
            except EOFError:
                if session.journal.draft:
                    print('Incomplete input', file=sys.stderr)
                    failed = True
                break
            except (SessionError, MonitorError, OSError, subprocess.TimeoutExpired) as exc:
                print(exc, file=sys.stderr)
                failed = True
    finally:
        session.close()
    return int(failed)
