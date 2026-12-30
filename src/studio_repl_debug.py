"""Map verified cell PCs back to numbered user submissions."""
import time
from studio_repl_integer import inspect_integer, word


class CellDebug:
    """Keep source debugging independent of the regular project debugger."""

    def __init__(self):
        self.pause_next = self.paused = False
        self.locations = {}
        self.breakpoints = set()
        self.origins = {}
        self.variables = []
        self.globals = {}

    def symbols(self, path):
        self.locations.clear()
        self.variables.clear()
        self.globals.clear()
        integers, active = {}, {}
        for line in path.read_text(encoding='utf-8', errors='replace').splitlines():
            fields = line.split()
            if len(fields) < 4 or not fields[0].isdigit():
                continue
            pc, unit, kind = int(fields[0]), fields[1], fields[2]
            if kind == 'S':
                origin = self.origins.get(line.split(' ', 4)[4])
                if origin:
                    cell, start, length = origin
                    row = int(fields[3]) - start + 1
                    if 1 <= row <= length:
                        self.locations[pc] = (cell, row)
            elif kind == 'T' and fields[4:6] == ['i', '4']:
                integers[unit, fields[3]] = fields[6] == '1'
            elif kind == 'V' and fields[4] == 'g' and (unit, fields[5]) in integers:
                if fields[7] in self.names:
                    self.globals[fields[7]] = fields[3], integers[unit, fields[5]]
            elif kind == 'V' and fields[4] in ('l', 'p') and (unit, fields[5]) in integers:
                record = [pc, None, fields[7], fields[3], integers[unit, fields[5]], fields[4]]
                self.variables.append(record)
                active[unit, fields[6]] = record
            elif kind == 'E' and (unit, fields[3]) in active:
                active[unit, fields[3]][1] = pc

    def position(self):
        fields = self.peer.request('REGS').split()
        return int(fields[0][3:]), int(fields[1][6:])

    def location(self):
        pc, depth = self.position()
        if pc not in self.locations:
            return f'Paused at PC {pc} in generated code (depth {depth})\n'
        cell, row = self.locations[pc]
        text = self.journal.cells[cell-1].splitlines()[row-1]
        return f'Paused at {cell}:{row} (depth {depth})  {text.strip()}\n'

    def live_values(self, include_globals=True):
        """Read guest words only at a stop. Nearer bindings shadow globals."""
        pc, _ = self.position()
        groups = {'Globals': {}, 'Parameters': {}, 'Locals': {}}
        if include_globals and self.global_words:
            for name, (offset, unsigned) in self.globals.items():
                raw = int(self.peer.request('GWORD', offset))
                groups['Globals'][name] = word(raw, unsigned)
        for start, end, name, offset, unsigned, scope in self.variables:
            if start + 1 < pc and end and pc < end:
                raw = int(self.peer.request('LOCAL', offset))
                group = 'Parameters' if scope == 'p' else 'Locals'
                groups[group][name] = word(raw, unsigned)
        return groups

    def frame_summary(self):
        """Report just the active call. The prompt command also includes globals."""
        groups = self.live_values(include_globals=False)
        lines = []
        for label in ('Parameters', 'Locals'):
            if groups[label]:
                lines.append(label)
                lines.extend(f'{name} = {value}' for name, value in groups[label].items())
        return '\n'.join(lines) or 'No live integer locals'

    def locals_dict(self):
        return {name: value for group in self.live_values().values()
                for name, value in group.items()}

    def evaluate(self, text):
        values = self.locals_dict()
        if self.journal.language == 'basic':
            text = text.lower()
            values = {key.lower(): value for key, value in values.items()}
        basic = self.journal.language == 'basic'
        unavailable = () if self.global_words else {n.lower() if basic else n for n in self.globals}
        return str(inspect_integer(text, values, basic, unavailable)) + '\n'

    def debug_command(self, verb, arg):
        if verb == ':debug':
            if arg == 'cancel':
                self.pause_next = False
                return 'Debug request cancelled\n'
            if arg:
                return 'Use :debug or :debug cancel\n'
            if self.paused:
                return 'Already paused. Use :continue first.\n'
            self.pause_next = True
            return 'Debug next submission\n'
        if verb in (':break', ':until'):
            if not arg and verb == ':break':
                self.breakpoints.clear()
                return 'Breakpoint cleared\n'
            if arg.count(':') != 1 or not all(part.isdecimal() for part in arg.split(':')):
                return f'Use {verb} cell:line\n'
            site = tuple(map(int, arg.split(':')))
            if site not in self.locations.values():
                return 'No executable code at that location\n'
            if verb == ':break':
                if site in self.breakpoints:
                    self.breakpoints.remove(site)
                    return f'Breakpoint removed at {arg}\n'
                self.breakpoints.add(site)
                return f'Breakpoint at {arg}\n'
            if self.paused:
                return self.resume(self.breakpoints | {site})
        if not self.paused:
            return 'No paused cell\n'
        if verb == ':hex':
            return f'0x{int(self.evaluate(arg)) & 0xffffffff:08X}\n'
        if verb == ':where':
            return self.location()
        if verb == ':locals':
            lines = []
            for group, entries in reversed(list(self.live_values().items())):
                if entries:
                    lines.append(group)
                    lines.extend(f'{name} = {value}' for name, value in entries.items())
            if self.globals and not self.global_words:
                lines.append('Globals require a GWORD1 monitor.')
            return '\n'.join(lines or ['No live integer locals']) + '\n'
        if verb == ':continue':
            return self.resume(self.breakpoints)
        return self.advance(verb)

    def resume(self, sites):
        # CELL1 offers one native PC stop. Use bounded stepping for multiple sites.
        if len(sites) > 1:
            return self.advance(':continue', sites)
        pc = next((pc for pc, site in self.locations.items() if site in sites), 0)
        self.peer.request('BREAK', pc)
        self.peer.request('CONTINUE')
        return self.finish()

    def advance(self, verb, sites=()):
        """Bound stepping through generated prologues and library code."""
        pc, depth = self.position()
        old = self.locations.get(pc)
        stops = {}
        for address, site in self.locations.items():
            if site in sites:
                stops.setdefault(site, address)
        deadline = time.monotonic() + 3
        for _ in range(4096):
            self.peer.request('STEP')
            if not self.peer.request('STATUS').startswith('paused'):
                return self.finish()
            pc, level = self.position()
            site = self.locations.get(pc)
            if pc in stops.values():
                return self.finish()
            if site and (site != old or depth != level):
                if (verb == ':step' or (verb == ':next' and level <= depth)
                        or (verb == ':out' and level < depth)):
                    return self.finish()
            if time.monotonic() >= deadline:
                break
        return 'Step limit reached. Continue to resume.\n' + self.finish()
