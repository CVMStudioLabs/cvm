"""Map verified cell PCs back to numbered user submissions."""
import ast
import time


def inspect_integer(text, values):
    """Evaluate a small, bounded expression tree without running guest code."""
    def visit(node):
        if isinstance(node, ast.Name) and node.id in values:
            return values[node.id]
        if isinstance(node, ast.Constant) and type(node.value) is int:
            return node.value
        if isinstance(node, ast.UnaryOp) and isinstance(node.op, (ast.UAdd, ast.USub)):
            value = visit(node.operand)
            return -value if isinstance(node.op, ast.USub) else value
        if isinstance(node, ast.BinOp):
            left, right = visit(node.left), visit(node.right)
            if isinstance(node.op, ast.Add):
                return left + right
            if isinstance(node.op, ast.Sub):
                return left - right
            if isinstance(node.op, ast.Mult):
                return left * right
            if isinstance(node.op, (ast.Div, ast.Mod)):
                if not right:
                    raise ValueError('Division by zero')
                quotient = abs(left) // abs(right)
                if (left < 0) != (right < 0):
                    quotient = -quotient
                return quotient if isinstance(node.op, ast.Div) else left - quotient * right
        raise ValueError('Use live integer locals and arithmetic only. Try :locals.')

    if len(text) > 256 or '++' in text or '--' in text:
        raise ValueError('Enter a short read-only expression.')
    try:
        return visit(ast.parse(text, mode='eval').body)
    except SyntaxError as error:
        raise ValueError('Enter a read-only expression or use :continue.') from error


class CellDebug:
    """Keep source debugging independent of the regular project debugger."""

    def __init__(self):
        self.pause_next = self.paused = False
        self.locations = {}
        self.breakpoints = set()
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

    def locals_dict(self):
        pc, _ = self.position()
        values = {}
        for start, end, name, offset in self.variables:
            if start + 1 < pc and end and pc < end:
                word = int(self.peer.request('LOCAL', offset))
                values[name] = word if word < 2**31 else word - 2**32
        return values

    def evaluate(self, text):
        values = self.locals_dict()
        if self.journal.language == 'basic':
            text = text.lower()
            values = {key.lower(): value for key, value in values.items()}
        return str(inspect_integer(text, values)) + '\n'

    def debug_command(self, verb, arg):
        if verb == ':debug':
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
        if verb == ':where':
            return self.location()
        if verb == ':locals':
            return ''.join(f'{name} = {value}\n' for name, value in self.locals_dict().items()) or 'No live integer locals\n'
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
