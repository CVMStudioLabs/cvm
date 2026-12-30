"""Incremental Studio sessions. A cell is one independently compiled input."""
from dataclasses import dataclass, field
import argparse
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import time

from studio_monitor_client import Client, MonitorError, board_summary
from studio_sdk import locate
import studio_repl_c
from studio_repl_diagnostics import ToolError, render
from studio_repl_debug import CellDebug
from studio_repl_integer import word


HELP = """Session
:help              Show commands. In Studio press Tab after a colon prefix.
:history [TEXT]    Find submissions and file attempts, for example :history twice
:vars              List declarations and readable integer values
:type NAME         Inspect a declaration, for example :type value
:cancel            Discard unfinished input without disarming Debug next
:reset             Start over and clear the session
:quit              Exit the CLI or reset the Studio prompt

Files
:load FILE         Execute trusted source on this target (quotes optional)
:debugfile FILE    Load and pause on the first executable submission
:discard           Drop pending file work and keep the session
:pending           Review a failed file submission and remaining source
:retry [SOURCE]    Repeat the failed row shown by :pending or supply replacement source
:skip              Skip the failed file submission without running anything
:resume            Run remaining file submissions after finishing a paused call
:export FILE       Write a new runnable program, for example :export demo.c
Studio Session → Save Session retains source and drafts for confirmed replay.
Save Transcript saves visible text and output only.

Debugging
:debug             Pause on the next executable submission. Use :debug cancel to disarm.
:break CELL:LINE   Toggle a stop, for example :break 1:2. No argument clears all.
:hex EXPR          Display a paused word in hexadecimal
:where             Show the paused location
:locals            Inspect integer locals, parameters and globals
:step              Step into a call
:next              Step over a call
:out               Step out of the current function
:until CELL:LINE   Run to a source location or another breakpoint
:continue          Resume execution

Device
:board             Show target status and capabilities
:details           Show the last runtime fault
"""
COMMANDS = tuple(line.split()[0] for line in HELP.splitlines() if line.startswith(':'))


class SessionError(Exception):
    """An input or target rejected an operation."""

    output = ''  # Successful submissions before a :load failure.


class Diagnostic(SessionError):
    """A diagnostic already mapped to user input."""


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


def basic_pending(text):
    depth = 0
    for line in text.splitlines():
        line = re.sub(r'"(?:[^"]|"")*"|\'.*', '', line).strip().lower()
        if re.match(r'^(function|sub|for|while|do|select)\b|^if\b.*\bthen$', line):
            depth += 1
        elif re.match(r'^(end\s+(function|sub|if|select|while)|next|wend|loop)\b', line):
            depth -= 1
    return depth > 0


def paste_cells(language, source):
    """Split only at completed prompt boundaries. Never run pasted commands."""
    if len(source.encode('utf-8')) > 32768 or '\0' in source:
        raise SessionError('Paste up to 32 KiB of text at a time.')
    pending = studio_repl_c.pending if language == 'C' else basic_pending
    journal = Journal(language.lower())
    for line in source.splitlines():
        if line.lstrip().startswith(':'):
            raise SessionError('Submit prompt commands separately.')
        if not line.strip() and not journal.draft:
            continue
        cell = journal.feed(line, pending)
        if cell is not None:
            journal.commit(cell.strip())
            if len(journal.cells) > 100:
                raise SessionError('Paste up to 100 submissions at once.')
    if journal.draft or not journal.cells:
        raise SessionError('Paste complete examples including the end of each block.')
    return journal.cells


BASIC_VARIABLE = re.compile(r'(?i)(?:dim|global)\s+(\w+)(?:\s+as\s+integer)?(?:\s*=\s*(.+))?')


class Session(CellDebug):
    """Compile one new unit per submission. Never execute the journal."""

    def __init__(self, language='basic', target='desktop', port=None):
        super().__init__()
        self.journal = Journal(language, target)
        if (target == 'usb') != bool(port):
            raise SessionError('USB requires an explicit serial port')
        self.port = port
        root, self.sdk = locate()
        self.tools, self.lib = root/'bin', root/'lib'
        self.temp = tempfile.TemporaryDirectory(prefix='cvm-repl-')
        self.path = Path(self.temp.name)
        self.peer = Client(self.tools, self.path/'volatile', desktop=target == 'desktop', port=port)
        self.retained_words = not port
        self.global_words = not port
        if port:
            try:
                info = self.peer.request('INFO')
                self.retained_words = 'GVALUE1' in info.split()
                self.global_words = 'GWORD1' in info.split()
                if 'CELL1' not in info.split():
                    raise SessionError(board_summary(info, port) +
                                       '\nBack up the board. In Studio choose USB setup → Save monitor UF2…')
                if self.peer.request('STATUS').split()[0] in ('running', 'paused', 'breakpoint'):
                    raise SessionError('Stop the active Pico 2 program before connecting')
                self.peer.request('RESET')
            except Exception:
                self.peer.close()
                self.temp.cleanup()
                raise
        self.prefix = 0
        self.layout = (b"", b"", b"")
        self.names = {}
        self.units = []
        # A VM upload can commit storage even when its initializer traps.
        self.bindings = {}
        self.declarations = {}
        self.loaded = []
        self.file_completed = []
        self.file_stop = None
        self.file_fault = None
        self.file_error = ''
        self.file_edit = None
        self.retry_paused = False
        self.faults = set()
        self.superseded = {}
        self.rejected_history = {}
        self.held = {}
        self.previous = []
        self.broken = False
        self.phase = ''
        self.details = ''

    def close(self):
        if self.port and not self.peer.closed:
            try:
                self.peer.request('RESET')
            except MonitorError:
                pass
        self.peer.close()
        self.temp.cleanup()

    def stage(self, name, *args, data=b''):
        p = subprocess.run([self.tools/name, *args], input=data, capture_output=True,
                           timeout=15, creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
        if p.returncode:
            raise ToolError(name, p.stderr.decode(errors='replace').strip() or name + ' failed', p.stdout)
        return p.stdout

    def basic(self, text, entry, names):
        """Promote only prompt-level integers, keeping routine locals local."""
        declaration = BASIC_VARIABLE.fullmatch(text)
        assignment = re.match(r'(?i)^(?:let\s+)?([a-z_]\w*)\s*=', text)
        definition = re.match(r'(?i)^(function|sub)\s+(\w+)', text)
        count = sum(v == 'INTEGER' for v in names.values())
        self.declaration = bool(declaration or definition)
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
        elif not re.match(r"(?i)^(print|call|if|for|while|do|select|rem|input|delay_ms|gpio_toggle|gpio_set|gpio_clear|i2c_write|uart_write)\b|^'", text):
            body = 'PRINT ' + text
        header = ''.join(f'GLOBAL {n}\n' for n, t in names.items() if t == 'INTEGER')
        source = self.path/(entry+'.bas')
        self.pending_unit = f'{routine}\nSUB {entry}()\n{body}\nEND SUB\n'
        self.origin = (source.as_posix(), header.count('\n') + (1 if routine else 3))
        source.write_text(header+self.pending_unit, encoding='utf-8')
        return self.stage('cvmbasic', '-g', '--session-globals', str(count), source.as_posix())

    def submit(self, text, file=None, first=1):
        self.tokens = b''
        try:
            self.phase = 'Compiling…'
            return self.run_cell(text.strip())
        except ToolError as exc:
            raise Diagnostic(render(exc, self.origin, text, self.tokens, file, first, self.origins)) from exc
        finally:
            self.phase = ''
            self.tokens = b''

    def run_cell(self, text):
        if not text:
            return ''
        if self.paused:
            raise SessionError('Paused. Use :step, :next, :continue or :reset')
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
        image = self.stage('cvmld', '--gc-sections', '--session', entry, candidate, '-g', self.path/(entry+'.cvmd'),
                           *self.previous, unit, *(p for p in libraries if p.exists()))
        if len(image) > 131072:
            raise SessionError('Session image full. Export and reset.')
        # Validate each append against immutable initial bytes, instructions
        # and wide operands before sending anything to a live device.
        prefix = int.from_bytes(image[8:12], 'little')
        code = 16 + prefix
        wide = code + 4 * int.from_bytes(image[12:16], 'little')
        layout = (image[16:code], image[code:wide], image[wide:-4])
        if not all(new.startswith(old) for new, old in zip(layout, self.layout)):
            raise SessionError('Link changed the committed layout. Export and reset.')
        try:
            self.phase = 'Executing…'
            armed = self.pause_next and not self.declaration
            debug = armed or bool(self.breakpoints)
            self.peer.upload(image, ram=True, cell=self.prefix, pause=debug)
        except MonitorError:
            self.broken = self.peer.closed
            if self.broken:
                self.hold(text, "uncertain")
            raise
        for name in names.keys() - self.names.keys():
            if names[name] == 'INTEGER' or names[name].startswith('extern '):
                number = len(self.units) + 1
                self.bindings[number] = (name, names[name])
                self.declarations[number] = ('DIM ' + name if names[name] == 'INTEGER'
                                             else names[name].removeprefix('extern '))
        self.units.append(self.pending_unit)
        self.names = names
        self.journal.commit(text)
        self.faults.add(len(self.journal.cells))
        self.prefix, self.layout = prefix, layout
        old, self.previous = self.previous, [candidate]
        if old:
            old[0].unlink(missing_ok=True)
        source, start = self.origin
        self.origins[source] = (len(self.journal.cells), start, len(text.splitlines()))
        self.symbols(self.path/(entry+'.cvmd'))
        if debug:
            self.paused = True
            if armed:
                self.pause_next = False
                pc, _ = self.position()
                return self.location() if pc in self.locations else self.advance(':step')
            result = self.debug_command(':continue', '')
        else:
            result = self.finish()
        if self.pause_next:
            result += 'Declaration installed. Debug next still armed for executable code.\n'
        return result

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
        self.paused = status.startswith(('paused', 'breakpoint'))
        if self.paused:
            return result + self.location()
        if not status.startswith('halted') or 'dropped=0 ' not in status:
            self.details = status
            cause = status.split(maxsplit=6)
            reason = cause[6].strip() if len(cause) > 6 else ''
            if 'dropped=0 ' not in status:
                reason = 'Console output was dropped'
            reason = reason or 'Execution stopped unexpectedly'
            if self.file_stop:
                self.retry_paused = False
                self.file_fault = self.file_stop
                self.file_error = reason
                self.file_stop = None
                reason += '. File stopped. Review with :pending, then :retry or :skip.'
            error = SessionError(reason[0].upper() + reason[1:])
            error.output = result
            raise error
        if self.file_stop:
            number, cell, line = self.file_stop
            if self.retry_paused:
                result = self.correction_notice(number) + result
                self.retry_paused = False
            self.file_completed.append(('Completed', line, cell))
        self.file_stop = None
        self.faults.discard(len(self.journal.cells))
        return result

    def hold(self, text, reason):
        self.held.setdefault(str(len(self.journal.cells)), []).append([text, reason])

    def retire(self, number, reason="superseded"):
        """Keep the VM numbering and transcript, omit this attempt from programs."""
        if number in self.faults:
            self.faults.remove(number)
            self.superseded[number] = reason

    def record_rejection(self, source, line, reason):
        """Keep a transcript-only row at its chronological VM boundary."""
        row = [self.loaded_path, line, source, reason]
        self.rejected_history.setdefault(len(self.journal.cells), []).append(row)
        return row

    def retire_file(self, reason):
        number = self.file_fault[0]
        if number is None:
            self.original_rejection[3] = reason
        else:
            self.retire(number, reason)

    def active_source(self, number):
        """Keep a retired binding at its original position without its failed code."""
        if number in self.superseded:
            return self.declarations.get(number)
        return self.journal.cells[number-1]

    def export(self, flat=False, selected=None):
        """Turn accepted cells into ordinary source without executing them."""
        if self.file_fault:
            raise SessionError('Resolve the file error before export. Use :retry, :skip or :discard.')
        if self.loaded:
            raise SessionError('Use :resume before exporting.')
        if self.faults:
            raise SessionError('Faulted or unfinished source. Review and replay or reset before export.')
        from textwrap import indent
        if selected is None:
            selected = set(range(len(self.units)))
        selected = {i for i in selected if self.active_source(i+1) is not None}
        prefix = 'example_step_'
        while any(prefix in cell.lower() for cell in self.journal.cells):
            prefix = '_' + prefix
        if self.journal.language == 'c':
            names, parts, calls = {}, ['#include <stdio.h>'], []
            for index, text in enumerate(self.journal.cells, 1):
                if index-1 not in selected:
                    continue
                text = self.active_source(index)
                definition, body = studio_repl_c.split(text, names, self.units[index-1])
                if text.startswith('#'):
                    parts.append(text)
                if definition:
                    parts.append(definition)
                if body and flat:
                    calls.append(indent(body, '    '))
                elif body:
                    name = f'{prefix}{index}'
                    parts.append(f'/** Run Interactive submission {index}. */\n'
                                 f'static int {name}(void)\n{{\n{indent(body, "    ")}\n    return 0;\n}}')
                    calls.append(f'    {name}();')
            main = ['/** Run the examples in submission order. */', 'int main(void)', '{',
                    *calls, '    return 0;', '}', '']
            return '\n\n'.join([*parts, '\n'.join(main)])
        globals_ = []
        for i, cell in enumerate(self.journal.cells):
            if i in selected:
                cell = self.active_source(i+1)
                m = re.match(r'(?i)^(?:(?:dim|global|let)\s+)?([a-z_]\w*)', cell)
                if m and self.names.get(m[1].lower()) == 'INTEGER':
                    name = 'GLOBAL ' + m[1].lower()
                    if name not in globals_:
                        globals_.append(name)
        calls, routines = [], []
        for index, unit in enumerate(self.units, 1):
            if index-1 not in selected or index in self.superseded:
                continue
            routine, _, body = unit.partition(f'\nSUB replcell{index}()\n')
            if routine:
                routines.append(routine)
            body = body.removesuffix('\nEND SUB\n')
            if body.strip() and flat:
                calls.append(indent(body, '    '))
            elif body.strip():
                name = f'{prefix}{index}'
                calls.append(f'    CALL {name}()')
                routines.append(f"' Interactive submission {index}\nSUB {name}()\n"
                                + indent(body, '    ') + '\nEND SUB')
        return '\n'.join([*globals_, 'SUB main()', *calls, 'END SUB', '',
                          '\n\n'.join(routines), ''])

    def execution_queue(self, items):
        """Stop at submission boundaries. Never interpret queued code as inspection."""
        if self.paused:
            raise SessionError('Finish the paused call with :continue first.')
        for index, item in enumerate(items):
            if self.paused:
                break
            yield index, item

    def file_rows(self):
        """One ordered view for the transcript and the USB approval window."""
        if self.file_stop or self.file_fault or self.loaded:
            yield from self.file_completed
        for state, row in [('Paused', self.file_stop), ('Failed', self.file_fault)]:
            if row:
                _, cell, line = row
                yield 'Rejected' if row[0] is None else state, line, cell
        if self.file_fault and self.file_edit and self.file_edit[0] != self.file_fault[1]:
            yield 'Latest rejected edit', self.file_fault[2], self.file_edit[0]
        for cell, line in self.loaded:
            yield 'Pending', line, cell

    def retry_preview(self):
        """Distinguish a failed row from both the loaded text and later draft."""
        if not self.file_fault:
            return ''
        source = self.file_fault[1]
        parts = []
        if self.file_original != source:
            parts.extend(['Originally loaded', self.file_original])
        if self.file_edit and self.file_edit[0] != source:
            parts.append('Edit and retry opens the latest rejected edit.')
        parts.extend(['Bare :retry repeats this failed row', source])
        return '\n'.join(parts)

    def pending_source(self):
        rows = [f'{state} {self.loaded_path}:{line}  {cell}' for state, line, cell in self.file_rows()]
        if self.file_fault:
            rows.append(self.retry_preview())
        return '\n'.join(rows or ['No pending file submissions.']) + '\n'

    def retry_source(self, number, source):
        """Reuse storage only for a matching, already committed declaration."""
        binding = self.bindings.get(number)
        if not binding:
            return source
        name, kind = binding
        if self.journal.language == 'basic':
            match = BASIC_VARIABLE.fullmatch(source)
            if match and match[1].lower() == name:
                return name + ' = ' + (match[2] or '0')
        else:
            names = {}
            try:
                _, body = studio_repl_c.split(source, names)
            except ValueError as exc:
                raise SessionError(str(exc)) from exc
            if names.get(name) == kind and body:
                return body
        return source

    def retained_value(self, name):
        """Inspect one known integer without evaluating a prompt submission."""
        supported = self.global_words if self.paused else self.retained_words
        if self.broken or self.peer.closed or not supported or name not in self.globals:
            return None
        offset, unsigned = self.globals[name]
        try:
            return word(int(self.peer.request('GWORD' if self.paused else 'GVALUE', offset)), unsigned)
        except (MonitorError, ValueError, OSError):
            return None

    def variable_rows(self):
        """Return display rows without adding cells or evaluating expressions."""
        for name, declaration in self.names.items():
            if name.startswith('#'):
                continue
            scalar = declaration == 'INTEGER' or declaration.startswith('extern ')
            kind = declaration
            if declaration.startswith('extern '):
                kind = re.sub(r'\b' + re.escape(name) + r'\b(?=\s*(?:\[|;))', '',
                              declaration.removeprefix('extern ')).rstrip(';').strip()
            value = self.retained_value(name) if scalar else None
            yield name, kind, str(value) if value is not None else ('unavailable' if scalar else '—')

    def function_signatures(self):
        """List accepted functions and BASIC subroutines without evaluating them."""
        if self.journal.language == 'basic':
            for source in self.journal.cells:
                if re.match(r'(?i)^(function|sub)\s+', source):
                    yield source.splitlines()[0].strip()
        else:
            for name, declaration in self.names.items():
                if not name.startswith('#') and not declaration.startswith('extern '):
                    yield ' '.join(declaration.split())

    def failed_name(self):
        if self.file_fault:
            binding = self.bindings.get(self.file_fault[0])
            if binding:
                return binding[0]
        return None

    def declaration_name(self, source):
        """Recognize a prompt declaration even before the compiler accepts it."""
        source = source.strip()
        if self.journal.language == 'basic':
            match = BASIC_VARIABLE.fullmatch(source)
            return match[1].lower() if match else None
        names = {}
        try:
            studio_repl_c.split(source, names)
        except ValueError:
            return None
        return next((n for n, kind in names.items() if kind.startswith('extern ')), None)

    def check_replacement(self, source):
        """Protect both intended and already committed destinations."""
        if not self.file_fault or not source:
            return
        binding = self.bindings.get(self.file_fault[0])
        if not binding:
            intended = self.declaration_name(self.file_original)
            if intended and intended not in self.names and self.declaration_name(source) != intended:
                raise SessionError(f'This line needs to declare {intended}. '
                                   'Correct the declaration or skip it explicitly.')
            return
        name = binding[0]
        basic = self.journal.language == 'basic'
        body = self.retry_source(self.file_fault[0], source.strip())
        assignment = (r'(?i)(?:let\s+)?' if basic else '') + re.escape(name) + r'\s*=(?!=)'
        if not re.match(assignment, body):
            example = name + ' = value' + ('' if basic else ';')
            raise SessionError(f'This replacement may leave {name} unchanged. '
                               f'Edit the original initializer or use {example}. '
                               'To abandon it, skip first and submit other code separately.')

    def correction_notice(self, number):
        """Report completion without evaluating the assignment a second time."""
        lines = ['Correction accepted.']
        if number in self.bindings:
            name = self.bindings[number][0]
            value = self.retained_value(name)
            if value is not None:
                lines.append(f'{name} = {value}')
        count = len(self.loaded)
        if count:
            noun = 'submission' if count == 1 else 'submissions'
            lines.append(f'{count} {noun} remaining. Choose Resume file or enter :resume.')
        else:
            lines.append('File complete.')
        return '\n'.join(lines) + '\n'

    def recover_file(self, retry, replacement):
        """Resolve one attempt. Never implicitly execute the next row."""
        if not self.file_fault or self.paused or self.broken:
            raise SessionError('No recoverable file fault.')
        number, cell, line = self.file_fault
        if retry:
            before = len(self.journal.cells)
            cell = replacement or cell
            try:
                self.check_replacement(replacement)
                result = self.submit(self.retry_source(number, cell), self.loaded_path, line)
            except Exception as exc:
                if not self.broken and isinstance(exc, SessionError):
                    # A bare repeat is an execution attempt, not a new edit.
                    if replacement:
                        self.file_edit = (cell, str(exc))
                    if len(self.journal.cells) == before:
                        self.record_rejection(cell, line, 'retry')
                if len(self.journal.cells) > before and not self.broken:
                    self.file_error = str(exc)
                    if number in self.bindings and before + 1 not in self.bindings:
                        self.bindings[before + 1] = self.bindings[number]
                    self.retire_file('superseded')
                    self.file_fault = (before + 1, cell, line)
                raise
            if number in self.bindings:
                self.bindings.setdefault(before + 1, self.bindings[number])
            if self.paused:
                if replacement:
                    self.file_edit = None
                self.retry_paused = True
                self.file_stop = (before + 1, cell, line)
            else:
                result = self.correction_notice(before + 1) + result
                self.file_completed.append(('Completed', line, cell))
        else:
            self.file_completed.append(('Skipped', line, cell))
            result = 'Skipped failed submission. Earlier effects remain.\n'
            name = self.failed_name()
            if name:
                value = self.retained_value(name)
                result += (f'{name} = {value} (retained). ' if value is not None else
                           f'{name} remains declared. Value unavailable. ')
                result += f'Inspect {name} before continuing.\n'
        self.retire_file('replaced' if retry else 'skipped')
        self.file_fault = None
        return result

    @staticmethod
    def file_declarations(language, text):
        """Recognize prompt declarations without compiling or running a row."""
        if language == 'basic':
            match = BASIC_VARIABLE.fullmatch(text)
            if match:
                return [match[1].lower()]
            routine = re.match(r'(?i)^(?:function|sub)\s+(\w+)', text)
            return [routine[1].lower()] if routine else []
        names = {}
        if not text.startswith('#'):
            try:
                studio_repl_c.split(text, names)
            except ValueError:
                pass  # The compiler reports malformed rows during file recovery.
        return names

    @staticmethod
    def prepare_source(path, language):
        """Freeze a file and reject internal conflicts before USB or execution."""
        if path.stat().st_size > 131072:
            raise SessionError('Source exceeds 128 KiB')
        journal = Journal(language)
        pending = basic_pending if journal.language == 'basic' else studio_repl_c.pending
        items = []
        declarations = {}
        for n, line in enumerate(path.read_text(encoding='utf-8-sig').splitlines(), 1):
            if line.lstrip().startswith(':'):
                raise SessionError(f'{path}:{n}: Commands are not allowed in source files')
            cell = journal.feed(line, pending)
            if cell is not None and cell.strip():
                first = n - cell.count('\n')
                for name in Session.file_declarations(language, cell.strip()):
                    if name in declarations:
                        raise SessionError(f'{path}:{first}: Duplicate declaration {name} '
                                           f'(first on line {declarations[name]}). No rows ran.')
                    declarations[name] = first
                items.append((cell, first))
        if journal.draft:
            raise SessionError(f'{path}:{n}: Incomplete source')
        return items, declarations

    def load_file(self, path, debug=False, items=None):
        if self.file_fault:
            raise SessionError('Resolve the file fault with :retry or :skip first.')
        if self.paused or self.loaded:
            raise SessionError('Finish the current call or file with :continue and :resume first.')
        if items is None:
            items, _ = self.prepare_source(path, self.journal.language)
        self.file_completed.clear()
        self.loaded, self.loaded_path = items, path
        if not debug:
            return self.run_loaded()
        was_armed = self.pause_next
        self.pause_next = True
        try:
            return self.run_loaded()
        finally:
            if not was_armed:
                self.pause_next = False

    def run_loaded(self):
        result = []
        count = 0
        for index, (cell, first) in self.execution_queue(self.loaded):
            count = index+1
            before = len(self.journal.cells)
            try:
                result.append(self.submit(cell, self.loaded_path, first))
                if self.paused:
                    self.file_edit = None
                    self.file_stop = (before + 1, cell, first)
                    self.file_original = cell
                else:
                    self.file_completed.append(('Completed', first, cell))
            except Exception as exc:
                message = str(exc) if isinstance(exc, Diagnostic) else f'{self.loaded_path}:{first}: {exc}'
                if not self.broken and isinstance(exc, SessionError):
                    # A compiler rejection has no VM identity. Keep its source
                    # outside the journal so retry never repeats prior writes.
                    number = before + 1 if len(self.journal.cells) > before else None
                    if number is None:
                        self.original_rejection = self.record_rejection(cell, first, 'pending')
                    self.file_original = cell
                    self.file_fault = (number, cell, first)
                    self.file_edit = None
                    self.file_error = message
                    self.loaded = self.loaded[count:]
                    message += '\nFile stopped. Use :pending, :retry or :skip.'
                else:
                    if not self.broken and len(self.journal.cells) == before:
                        self.hold(cell, 'rejected')
                    for source, _ in self.loaded[count:]:
                        self.hold(source, 'unsubmitted')
                    self.loaded = []
                error = SessionError(message)
                error.output = ''.join(result) + getattr(exc, 'output', '')
                raise error from exc
        self.loaded = self.loaded[count:]
        if self.loaded:
            result.append(f'{len(self.loaded)} remaining. Finish the call, then use :resume.\n')
        return ''.join(result)

    def history_state(self, number):
        if number in self.superseded:
            return f' [{self.superseded[number]}]'
        if number not in self.faults:
            return ''
        if number == len(self.journal.cells):
            if self.broken or self.peer.closed:
                return ' [interrupted]'
            if self.paused:
                return ' [paused]'
        return ' [faulted]'

    def history_lines(self, query):
        """Rejected file rows have a location, never a debugger cell number."""
        query = query.casefold()
        for index in range(len(self.journal.cells) + 1):
            if index:
                source = self.journal.cells[index-1]
                if query in source.casefold():
                    yield f'{index}  {source}{self.history_state(index)}\n'
            for path, line, source, reason in self.rejected_history.get(index, ()):
                if query in source.casefold():
                    yield f'{path}:{line}  {source} [rejected, {reason}]\n'

    def command(self, line):
        verb, _, arg = line.strip().partition(' ')
        arg = arg.strip()
        if verb in (':debug', ':break', ':where', ':hex', ':step', ':next', ':out', ':until', ':continue', ':locals'):
            try:
                return self.debug_command(verb, arg)
            except ValueError as error:
                raise SessionError(str(error)) from error
        if verb == ':details':
            return (self.details or 'No runtime fault recorded') + '\n'
        if verb == ':help':
            return HELP
        if verb == ':reset':
            self.reset()
            return 'Session reset\n'
        if verb == ':board' and self.journal.target == 'sim':
            return self.peer.request('BOARD') + '\n'
        if verb == ':board':
            if self.port:
                info = self.peer.request('INFO')
                return (board_summary(info, self.port) + '\nCapabilities: ' + info + '\n'
                        + self.peer.request('DEVICES') + '\n')
            return 'Desktop VM · local execution, no board connected\n'
        if verb == ':history':
            matches = self.history_lines(arg)
            return ''.join(matches) or ('No matching submissions.\n' if arg else 'No submissions yet.\n')
        if verb == ':vars':
            rows = list(self.variable_rows())
            if not rows:
                return 'No declarations yet.\n'
            return 'Name  Type  Value\n' + ''.join(f'{n}  {t}  {v}\n' for n, t, v in rows)
        if verb == ':type':
            name = arg.lower() if self.journal.language == 'basic' else arg
            if name not in self.names:
                raise SessionError('Unknown name ' + arg)
            return self.names[name] + '\n'
        if verb == ':export' and arg:
            source = self.export()
            with Path(arg).expanduser().open('x', encoding='utf-8') as out:
                out.write(source)
            return 'Saved ' + arg + '\n'
        if verb in (':load', ':debugfile') and arg:
            if len(arg) >= 2 and arg[0] in ('"', "'") and arg[-1] == arg[0]:
                arg = arg[1:-1]
            return self.load_file(Path(arg).expanduser(), verb == ':debugfile')
        if verb == ':discard' and not arg:
            if not self.loaded and not self.file_fault:
                return 'No pending file submissions.\n'
            count = len(self.loaded)
            self.loaded.clear()
            self.file_stop = None
            notice = ''
            if self.file_fault:
                notice = ('Rejected' if self.file_fault[0] is None else 'Failed') + ' submission discarded. '
                self.retire_file('discarded')
                self.file_fault = None
            remaining = (f'Discarded {count} unsubmitted.' if count else 'No remaining submissions.')
            return notice + remaining + ' Session preserved. Earlier effects remain.\n'
        if verb == ':pending' and not arg:
            return self.pending_source()
        if verb == ':retry' or (verb == ':skip' and not arg):
            return self.recover_file(verb == ':retry', arg)
        if verb == ':resume' and not arg:
            if self.file_fault:
                raise SessionError('File stopped. Review with :pending, then :retry or :skip.')
            if not self.loaded:
                if self.held:
                    raise SessionError('No pending file submissions. :resume only continues a live file. '
                                       'Use Review and replay… for inactive saved rows.')
                raise SessionError('No pending file submissions.')
            return self.run_loaded()
        raise SessionError('Unknown command or missing argument. Try :help')

    def reset(self):
        language, target = self.journal.language, self.journal.target
        self.close()
        self.__init__(language, target, self.port)

    def line(self, line, file=None, row=1):
        if line.strip() == ':cancel':
            self.journal.draft.clear()
            return ''
        if line.lstrip().startswith(':'):
            if self.journal.draft and line.strip() not in (':help', ':reset', ':history', ':vars', ':debug cancel'):
                raise SessionError('Finish the pending block or use :cancel first.')
            return self.command(line)
        if self.paused:
            try:
                return self.evaluate(line.strip())
            except ValueError as error:
                raise SessionError(str(error)) from error
        text = self.journal.feed(line, basic_pending if self.journal.language == 'basic'
                                 else studio_repl_c.pending)
        if text is None:
            return ''
        first = row - text.count('\n') if file else 1
        return self.submit(text, file, first)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--language', '-l', choices=['basic', 'c'], default='basic')
    targets = parser.add_mutually_exclusive_group()
    targets.add_argument('--target', choices=['desktop', 'sim'], default='desktop')
    targets.add_argument('--port', help='Use the physical Pico 2 over USB, RAM only')
    options = parser.parse_args()
    if sys.stdin.isatty():
        try:
            import readline  # Optional terminal editing and in-memory history.
        except ImportError:
            pass
    try:
        session = Session(options.language, 'usb' if options.port else options.target, options.port)
    except (SessionError, OSError, MonitorError) as exc:
        parser.error(str(exc))
    failed = False
    try:
        while True:
            try:
                prompt = '... ' if session.journal.draft else '>>> '
                line = input(prompt if sys.stdin.isatty() else '')
                if line.strip() == ':quit':
                    break
                print(session.line(line), end='', flush=True)
            except KeyboardInterrupt:
                print('Session closed', file=sys.stderr)
                return 130
            except EOFError:
                if session.journal.draft:
                    print('Incomplete input', file=sys.stderr)
                    failed = True
                break
            except (SessionError, MonitorError, OSError, UnicodeError, subprocess.TimeoutExpired) as exc:
                if isinstance(exc, SessionError):
                    print(exc.output, end='', flush=True)
                print('Error:', exc, file=sys.stderr)
                failed = True
    finally:
        session.close()
    return int(failed)
