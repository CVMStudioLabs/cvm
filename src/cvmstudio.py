#!/usr/bin/env python3
"""Edit, build and debug local CVM projects."""
import argparse
from pathlib import Path
import re
import signal
import subprocess
import sys

from studio_session import EXAMPLES, Session, create, new_project

PANES = ('Build', 'Console', 'OLED', 'VM')
HELP = [
    'CVM Studio   /   Keyboard reference',
    '',
    '^S  Save all files          ^N  Next file',
    '^B  Build and verify        ^E  Next diagnostic',
    '^R  Run project             ^D  Open debugger (q returns)',
    '^L  Next output pane        ^P / ^V  Scroll output up / down',
    '^Z  Undo                    ^F  Find forward, wrapping',
    '^G  Go to line              ^Q  Quit',
    'Arrows, Home, End, Page Up/Down, Delete, Backspace, Tab',
    '',
    '^T  Select target           ^Y  Toggle Debug / Release',
    'Build, Run and Debug save all edits first.',
    'In the debugger try break main, c, next, locals, controls.',
    'Press any key to return.'
]
TOKENS = re.compile(r'//.*|/\*.*?\*/|"(?:[^"\\]|\\.)*"|#\w+|'
                    r'\b(?:int|char|void|unsigned|static|volatile|if|else|'
                    r'while|for|return|struct|const|long|sizeof|break)\b|\b\d+\b')


def put(screen, y, x, text, style=0):
    height, width = screen.getmaxyx()
    if 0 <= y < height and 0 <= x < width - 1:
        # Keep terminal controls from source or guest output out of the UI.
        text = ''.join(c if c.isprintable() else '?' for c in text[:width-x-1])
        try:
            screen.addstr(y, x, text, style)
        except curses.error:
            pass  # A resize or a wide glyph can cross the last column.


def picker(screen):
    names = list(EXAMPLES)
    index = 0
    while True:
        screen.erase()
        h, w = screen.getmaxyx()
        put(screen, 0, 1, 'CVM STUDIO   /   Virtual Feather and Desktop VM', accent)
        put(screen, 2, 1, 'Open a local example     Up/Down   Enter   Q quit')
        top = max(0, index - max(0, h - 7))
        for row, name in enumerate(names[top:]):
            put(screen, 4 + row, 1, '  %-11s %s' % (name, EXAMPLES[name][0]),
                curses.A_REVERSE if name == names[index] else 0)
        folder = Path.home() / 'CVM' / names[index]
        path = folder / 'project.json'
        put(screen, h - 1, 1, ('Open ' if path.exists() else 'Create ') + str(path), accent)
        key = screen.get_wch()
        if key in ('q', '\x11', '\x1b'):
            return None
        if key in ('\n', '\r', curses.KEY_ENTER):
            return path if path.exists() else create(names[index], folder)
        if key in (curses.KEY_UP, 'k'):
            index = (index - 1) % len(names)
        if key in (curses.KEY_DOWN, 'j'):
            index = (index + 1) % len(names)


class Workspace:
    def __init__(self, screen, session):
        self.screen, self.session = screen, session
        self.pane = self.scroll = 0
        self.message = str(session.path)
        self.find = ''

    def prompt(self, label):
        value = ''
        while True:
            h, w = self.screen.getmaxyx()
            self.screen.move(h-1, 0)
            self.screen.clrtoeol()
            put(self.screen, h-1, 0, (label + value)[-max(1, w-2):], accent)
            key = self.screen.get_wch()
            if key in ('\n', '\r', curses.KEY_ENTER):
                return value
            if key == '\x1b':
                return ''
            if key in (curses.KEY_BACKSPACE, '\b', '\x7f'):
                value = value[:-1]
            elif isinstance(key, str) and key.isprintable():
                value += key

    def draw(self):
        screen, session = self.screen, self.session
        buf = session.buffers[session.active]
        screen.erase()
        h, w = screen.getmaxyx()
        if h < 10 or w < 36:
            put(screen, 0, 0, 'Resize to 36 x 10 or larger')
            screen.refresh()
            return
        log_rows = min(h-7, 9 if self.pane == 2 else min(9, h // 4))
        self.rows = h - 5 - log_rows
        y, x = buf.location
        dirty = any(b.dirty for b in session.buffers)
        identity = 'edited' if dirty else session.resources.get('checksum', 'unbuilt')
        put(screen, 0, 0, ' STUDIO  %s  %s  %s' %
            (session.plan.options[1] + ' ' + session.plan.build_type, identity, ' + '.join(session.plan.devices)), accent)
        tabs = '   '.join(('[%s]' if b is buf else '%s') %
                          (b.path.name + ('*' if b.dirty else '')) for b in session.buffers)
        put(screen, 1, 0, ' %d:%d  %s' % (y+1, x+1, tabs), curses.A_BOLD)
        lines = buf.text.split('\n')
        gutter = max(4, len(str(len(lines))) + 1)
        col = len(lines[y][:x].expandtabs(4))
        buf.top = min(y, max(buf.top, y - self.rows + 1))
        buf.left = min(col, max(buf.left, col - w + gutter + 3))
        errors = {i.row for i in session.issues if i.path == buf.path}
        for row, line in enumerate(lines[buf.top:buf.top+self.rows], 2):
            number = buf.top + row - 1
            put(screen, row, 0, str(number).rjust(gutter-1),
                alert if number in errors else accent if number == y+1 else curses.A_DIM)
            line = line.expandtabs(4)[buf.left:buf.left+w-gutter-1]
            put(screen, row, gutter, line)
            for match in TOKENS.finditer(line):
                word = match.group()
                style = literal if word[0] in '/"' or word.isdigit() else accent
                put(screen, row, gutter+match.start(), word, style)
        title = '  '.join(('[%s]' if i == self.pane else '%s') % name
                          for i, name in enumerate(PANES))
        put(screen, self.rows+2, 0, ' '+title+'    ^L switch   ^P/^V scroll', accent)
        output = (session.build, session.console, session.display, session.runtime)[self.pane]
        chunks = []
        for line in output.expandtabs(4).splitlines():
            chunks.extend(line[i:i+w-2] for i in range(0, max(1, len(line)), w-2))
        self.scroll = max(0, min(self.scroll, len(chunks)-log_rows))
        for i, line in enumerate(chunks[self.scroll:self.scroll+log_rows]):
            put(screen, self.rows+3+i, 1, line)
        put(screen, h-2, 0, self.message, alert if 'failed' in self.message else 0)
        put(screen, h-1, 0, '^H Help  ^R Run  ^D Debug  ^Q Quit  ^S Save  ^B Build  ^E Error  ^N File',
            curses.A_REVERSE)
        screen.move(2+y-buf.top, gutter+col-buf.left)
        screen.refresh()

    def debug(self, command):
        curses.def_prog_mode()
        curses.endwin()
        previous = signal.getsignal(signal.SIGINT)
        try:
            # cvmdbg owns stdin and stderr. Guest stdout goes to the console.
            # Ctrl-C belongs to the debugger while a guest is running.
            signal.signal(signal.SIGINT, signal.SIG_IGN)
            with subprocess.Popen(command, stdout=subprocess.PIPE) as child:
                output = bytearray()
                while True:
                    chunk = child.stdout.read1(8192)
                    if not chunk:
                        break
                    output.extend(chunk)
                    del output[:-65536]
                return child.wait(), bytes(output)
        finally:
            signal.signal(signal.SIGINT, previous)
            curses.reset_prog_mode()
            self.screen.clear()

    def handle(self, key):
        session = self.session
        buf = session.buffers[session.active]
        y, x = buf.location
        old = buf.text
        actions = {'\x02': 'build', '\x12': 'run', '\x04': 'debug'}
        if key == '\x11':
            return (not any(b.dirty for b in session.buffers) or
                    self.prompt('Discard unsaved edits? Type yes: ') == 'yes')
        if key in ('\x08', curses.KEY_F1):
            self.screen.erase()
            for row, line in enumerate(HELP):
                put(self.screen, row, 0, line, accent if row == 0 else 0)
            self.screen.get_wch()
        elif key in ('\x14', '\x19'):
            mode = session.plan.build_type
            target = session.plan.options[1]
            if key == '\x14':
                target = self.prompt('vm/sim/sim-feather/sim-pico2/sim-f446re: ')
                if not target:
                    return False
            else:
                mode = 'Release' if mode == 'Debug' else 'Debug'
            session.configure(mode, target)
            self.message = 'Saved ' + target + ' / ' + mode
        elif key in actions:
            self.pane = self.scroll = 0
            self.message = 'Building...'
            self.draw()
            self.message = session.execute(actions[key], self.debug)
            if self.message == 'Build failed' and session.issues:
                self.message += ' | ' + session.jump()
            elif session.resources and actions[key] != 'build':
                self.pane = 3 if session.runtime else 1
                if session.display:
                    if not session.console:
                        self.pane = 2
                    self.message += ' | ^L switch panes for OLED'
        elif key == '\x13':
            session.save()
            self.message = 'Saved ' + str(buf.path)
        elif key == '\x0e':
            session.active = (session.active + 1) % len(session.buffers)
        elif key == '\x05':
            self.message = session.jump()
        elif key == '\x0c':
            self.pane = (self.pane + 1) % len(PANES)
            self.scroll = 0
        elif key in ('\x10', '\x16'):
            self.scroll += -1 if key == '\x10' else 1
        elif key == '\x1a':
            if buf.history:
                buf.text, buf.pos = buf.history.pop()
        elif key == '\x06':
            self.find = self.prompt('Find: ') or self.find
            if self.find:
                pos = buf.text.find(self.find, buf.pos+1)
                if pos < 0:
                    pos = buf.text.find(self.find)
                if pos >= 0:
                    buf.pos = pos
                else:
                    self.message = 'No match'
        elif key == '\x07':
            number = self.prompt('Line: ')
            if number:
                buf.goto(int(number)-1, 0)
        elif key in (curses.KEY_LEFT, curses.KEY_RIGHT):
            buf.pos = max(0, min(len(buf.text), buf.pos + (-1 if key == curses.KEY_LEFT else 1)))
        elif key in (curses.KEY_HOME, curses.KEY_END):
            buf.goto(y, 0 if key == curses.KEY_HOME else len(buf.text))
        elif key in (curses.KEY_UP, curses.KEY_DOWN, curses.KEY_PPAGE, curses.KEY_NPAGE):
            step = self.rows if key in (curses.KEY_PPAGE, curses.KEY_NPAGE) else 1
            buf.goto(y + (-step if key in (curses.KEY_UP, curses.KEY_PPAGE) else step), x)
        elif key in (curses.KEY_BACKSPACE, '\x7f'):
            buf.edit(before=1)
        elif key == curses.KEY_DC:
            buf.edit(after=1)
        elif key in ('\n', '\r', curses.KEY_ENTER):
            prefix = buf.text[buf.pos-x:buf.pos]
            buf.edit('\n' + re.match(r'[ \t]*', prefix).group())
        elif key == '\t':
            buf.edit('  ')
        elif isinstance(key, str) and key.isprintable():
            buf.edit(key)
        if old != buf.text:
            session.reset()
            self.message = 'Source changed | ^B build or ^R run'
        return False


def interactive(screen, path):
    global accent, literal, alert
    curses.raw()
    accent, literal, alert = curses.A_BOLD, curses.A_DIM, curses.A_REVERSE
    if curses.has_colors() and curses.COLORS >= 8:
        background = curses.COLOR_BLACK
        try:
            curses.use_default_colors()
            background = -1
        except curses.error:
            pass
        for index, color in enumerate((curses.COLOR_CYAN, curses.COLOR_GREEN, curses.COLOR_RED), 1):
            curses.init_pair(index, color, background)
        accent, literal, alert = [curses.color_pair(i) | curses.A_BOLD for i in (1, 2, 3)]
    if path is None:
        path = picker(screen)
    if path is None:
        return
    workspace = Workspace(screen, Session(path))
    while True:
        workspace.draw()
        key = screen.get_wch()
        if min(screen.getmaxyx()) < 10 or screen.getmaxyx()[1] < 36:
            if key != '\x11':
                continue
        try:
            if workspace.handle(key):
                return
        except (ValueError, TypeError, OSError, RecursionError) as error:
            workspace.message = 'Action failed | ' + str(error)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('project', nargs='?', type=Path, help='project JSON or new directory')
    parser.add_argument('--new', choices=[*EXAMPLES, 'project'], help='copy an example and exit')
    args = parser.parse_args()
    if args.new:
        if not args.project:
            parser.error('--new needs a destination directory')
        print(new_project(args.project) if args.new == 'project' else create(args.new, args.project))
        return
    if not sys.stdin.isatty() or not sys.stdout.isatty():
        parser.error('open Studio in a terminal')
    global curses
    import curses
    curses.wrapper(interactive, args.project)


if __name__ == '__main__':
    try:
        main()
    except (ValueError, TypeError, OSError, ImportError, RecursionError) as error:
        sys.exit('cvmstudio: ' + str(error))
