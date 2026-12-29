"""Map verified cell PCs back to numbered user submissions."""
import time


class CellDebug:
    """Keep source debugging independent of the regular project debugger."""

    def __init__(self):
        self.pause_next = self.paused = False
        self.locations = {}
        self.break_at = None
        self.origins = {}
        self.variables = []

    def symbols(self, path):
        self.locations.clear()
        self.variables.clear()
        integers, active = set(), {}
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
                integers.add((unit, fields[3]))
            elif kind == 'V' and fields[4] in ('l', 'p') and (unit, fields[5]) in integers:
                record = [pc, None, fields[7], fields[3]]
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

    def debug_command(self, verb, arg):
        if verb == ':debug':
            self.pause_next = True
            return 'Debug next submission\n'
        if verb == ':break':
            if not arg:
                self.break_at = None
                return 'Breakpoint cleared\n'
            if arg.count(':') != 1 or not all(part.isdecimal() for part in arg.split(':')):
                return 'Use :break cell:line\n'
            site = tuple(map(int, arg.split(':')))
            if site not in self.locations.values():
                return 'No executable code at that location\n'
            self.break_at = site
            return f'Breakpoint at {arg}\n'
        if not self.paused:
            return 'No paused cell\n'
        if verb == ':where':
            return self.location()
        if verb == ':locals':
            pc, _ = self.position()
            result = []
            for start, end, name, offset in self.variables:
                if start + 1 < pc and end and pc < end:
                    word = int(self.peer.request('LOCAL', offset))
                    result.append(f'{name} = {word if word < 2**31 else word-2**32}\n')
            return ''.join(result) or 'No live integer locals\n'
        if verb == ':continue':
            pc = next((pc for pc, site in self.locations.items() if site == self.break_at), 0)
            self.peer.request('BREAK', pc)
            self.peer.request('CONTINUE')
            return self.finish()
        return self.advance(verb)

    def advance(self, verb):
        """Bound stepping through generated prologues and library code."""
        pc, depth = self.position()
        old = self.locations.get(pc)
        deadline = time.monotonic() + 3
        for _ in range(4096):
            self.peer.request('STEP')
            if not self.peer.request('STATUS').startswith('paused'):
                return self.finish()
            pc, level = self.position()
            site = self.locations.get(pc)
            if site and (site != old or depth != level) and (verb != ':next' or level <= depth):
                break
            if time.monotonic() >= deadline:
                break
        return self.location()
