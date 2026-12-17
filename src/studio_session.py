"""Editor and simulator session. This module also runs without a terminal."""
from dataclasses import dataclass
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

from cvmproject import BIN, SDK, catalog, project, render_oled, require

EXAMPLES = {
    'weather': ('Sensor, disconnect and OLED', 'simulation/weather.c'),
    'counter': ('Two C files and a header', 'counter/main.c'),
    'hello': ('Console output', 'simulation/hello.c'),
    'led': ('Toggle the board LED', 'simulation/led.c'),
    'timer': ('Virtual delay', 'simulation/timer.c'),
    'events': ('Inject a debugger event', 'hal/events.c'),
    'emc2101': ('Temperature sensor', 'peripherals/temperature.c'),
    'ssd1306': ('OLED greeting', 'simulation/display.c'),
}


def create(name, folder):
    """Copy a starter into a new directory. Never edit SDK examples in place."""
    examples = SDK / 'examples'
    source = examples / EXAMPLES[name][1]
    folder.mkdir(parents=True)
    shutil.copyfile(source, folder / source.name)
    path = folder / 'project.json'
    if name == 'weather':
        for suffix in ('json', 'trace'):
            shutil.copyfile(source.with_suffix('.' + suffix),
                            path if suffix == 'json' else folder / 'weather.trace')
        return path
    data = dict(schema=1, board='sim-feather', source=source.name,
                devices={}, requires=[], pins=[], trace=None)
    if name == 'counter':
        data['build'] = dict(sources=['counter.c'], headers=['counter.h'])
        for filename in ('counter.c', 'counter.h'):
            shutil.copyfile(source.parent / filename, folder / filename)
    elif name in ('emc2101', 'ssd1306'):
        item = catalog(SDK)[name]
        data.update(devices={name: item['version']}, requires=item['requires'])
    else:
        if name in ('led', 'events'):
            data['build'] = dict(flags=['--gc-sections'])
        data['requires'] = {'timer': ['CVM_MILLIS', 'CVM_DELAY_MS'],
                            'events': ['CVM_EVENT_POLL'],
                            'led': ['CVM_GPIO_TOGGLE']}.get(name, [])
    path.write_text(json.dumps(data, indent=2) + '\n', encoding='utf-8')
    return path


class Buffer:
    def __init__(self, path):
        self.path = path
        self.original = path.read_bytes()
        raw = self.original.decode('utf-8')
        self.eol = '\r\n' if '\r\n' in raw else '\n'
        self.saved = self.text = raw.replace('\r\n', '\n')
        self.pos = self.top = self.left = 0
        self.history = []

    @property
    def dirty(self):
        return self.text != self.saved

    @property
    def location(self):
        return (self.text.count('\n', 0, self.pos),
                self.pos - self.text.rfind('\n', 0, self.pos) - 1)

    def goto(self, row, col):
        lines = self.text.split('\n')
        row = max(0, min(row, len(lines) - 1))
        self.pos = sum(len(s) + 1 for s in lines[:row]) + max(0, min(col, len(lines[row])))

    def edit(self, value='', before=0, after=0):
        start = max(0, self.pos - before)
        self.history.append((self.text, self.pos))
        del self.history[:-100]
        self.text = self.text[:start] + value + self.text[self.pos + after:]
        self.pos = start + len(value)

    def check(self):
        require(self.path.read_bytes() == self.original,
                self.path.name + ' changed on disk. Reopen before saving or building.')

    def save(self):
        if self.dirty:
            data = self.text.replace('\n', self.eol).encode('utf-8')
            with tempfile.NamedTemporaryFile(dir=self.path.parent, delete=False) as out:
                temp = Path(out.name)
                try:
                    out.write(data)
                    out.close()
                    shutil.copymode(self.path, temp)
                    self.check()
                    os.replace(temp, self.path)
                finally:
                    if temp.exists():
                        temp.unlink()
            self.original, self.saved = data, self.text


@dataclass
class Diagnostic:
    path: Path
    row: int
    col: int
    message: str


def diagnostics(log):
    for line in log.splitlines():
        match = re.match(r'^(.+?):(\d+)(?::(\d+))?: (.+)$', line)
        if match:
            path, row, col, message = match.groups()
            yield Diagnostic(Path(path), int(row), int(col or 1), message)


def decode(output):
    return output.decode('utf-8', errors='replace')


class Session:
    def __init__(self, path):
        self.path = path.resolve()
        self.plan = self.load()
        self.buffers = [Buffer(p) for p in self.plan.sources + self.plan.headers]
        self.active = 0
        self.reset()

    def load(self):
        return project(str(self.path), catalog(SDK))

    def reset(self):
        self.build = self.console = self.runtime = self.display = ''
        self.pixels = b''
        self.resources = {}
        self.issues = []
        self.issue = -1

    def save(self):
        for buf in self.buffers:
            buf.check()
        for buf in self.buffers:
            buf.save()

    def jump(self):
        if not self.issues:
            return 'No source diagnostics'
        self.issue = (self.issue + 1) % len(self.issues)
        item = self.issues[self.issue]
        for index, buf in enumerate(self.buffers):
            if item.path == buf.path:
                self.active = index
                buf.goto(item.row - 1, item.col - 1)
                return item.message
        return '%s:%d %s' % (item.path.name, item.row, item.message)

    def execute(self, action, debug=None, run=subprocess.run):
        """Build every time. Only a freshly verified image reaches either runner."""
        self.reset()
        require(self.load() == self.plan, 'Project changed. Reopen before building.')
        self.save()
        with tempfile.TemporaryDirectory(prefix='cvmstudio-') as folder:
            image = Path(folder) / 'app.cvm'
            vm = [BIN/'cvm', *self.plan.options]
            for command in (self.plan.compile(image), vm + ['--verify', '--resources', image]):
                result = run(command, capture_output=True, stdin=subprocess.DEVNULL)
                self.build += decode(result.stderr)
                if result.returncode:
                    self.issues = list(diagnostics(self.build))
                    return 'Build failed'
            self.resources = dict(line.split() for line in decode(result.stdout).splitlines())
            self.build += 'Verified ' + self.resources['checksum'] + '\n' + decode(result.stdout)
            self.issues = list(diagnostics(self.build))
            if action == 'build':
                return 'Build passed'
            if action == 'debug':
                status, output = debug([BIN/'cvmdbg', '--tui', *self.plan.options, image])
                self.console = decode(output)
                return 'Debugger exit %d' % status
            capture = Path(folder) / 'frames.pbm'
            if 'ssd1306' in self.plan.devices:
                vm.extend(['--capture', capture])
            result = run(vm + ['--budget', '1000000', image],
                                    stdin=subprocess.DEVNULL, capture_output=True)
            self.console = decode(result.stdout)
            self.runtime = decode(result.stderr)
            if not self.runtime and capture.exists():
                # Every PBM frame ends with 1024 bytes of packed pixels.
                with capture.open('rb') as frames:
                    frames.seek(-1024, os.SEEK_END)
                    self.pixels = frames.read()
                    self.display = render_oled(self.pixels)
            return 'Guest exit %d' % result.returncode
