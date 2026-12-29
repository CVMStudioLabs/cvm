"""Translate tool diagnostics to prompt input or physical :load file lines."""
import re
from pathlib import Path


class ToolError(Exception):
    """Keep the failing stage so flattened and physical lines stay distinct."""

    def __init__(self, tool, message, output):
        super().__init__(message)
        self.tool = tool
        self.output = output


def token_position(folder, tokens, row, identifier, scanning):
    """Pair scanner records with cvmpp's per-token physical coordinates."""
    records = iter(tokens.splitlines())
    path = None
    candidate = None
    for location in (folder/'locations').read_text(encoding='utf-8', errors='replace').splitlines():
        if location.startswith('@'):
            path = location[1:]
            continue
        token = next(records, None)
        if token is None:
            # A scanner error stops just before emitting the invalid token.
            if scanning:
                return path, *map(int, location.split())
            break
        if scanning:
            continue
        index = int(token.partition(b':')[0])
        if index > row:
            break
        if index == row:
            position = path, *map(int, location.split())
            if identifier and token.endswith(b' id ' + identifier.encode()):
                return position
            if candidate is None:
                # A line-only generator error does not identify a token.
                candidate = (path, position[1], None)
    return candidate


def excerpt(line, column):
    """Underline the token at a one-based byte column, preserving indentation."""
    prefix = line.encode()[:max(0, column-1)].decode(errors='ignore')
    word = re.match(r'\w+', line[len(prefix):])
    return '\n' + line.expandtabs() + '\n' + ' ' * len(prefix.expandtabs()) + '^' * (
        len(word[0]) if word else 1)


def input_column(compiled, line, column):
    """Undo expression wrappers or locate a unique token after a declaration rewrite."""
    if compiled == line:
        return column
    trimmed = line.strip()
    offset = compiled.find(trimmed)
    if offset >= 0:
        column += len(line) - len(line.lstrip()) - offset
        return column if 1 <= column <= len(line) + 1 else None
    token = re.match(r'\w+|\S', compiled[column-1:])
    if token and line.count(token[0]) == 1:
        return line.index(token[0]) + 1
    return None


def render(error, origin, text, tokens, file, first, origins):
    """Avoid exposing generated paths, headers, prologues or recovery cascades."""
    source, start = origin
    lines = text.split('\n')
    leading = len(text) - len(text.lstrip())
    skipped = text[:leading].count('\n')
    generated = Path(source).read_text(encoding='utf-8').splitlines()
    messages = []
    fallback = ''
    for diagnostic in str(error).splitlines():
        note = re.fullmatch(r'(.+?):(\d+):(\d+): note: (.*)', diagnostic)
        if note and note[1] in origins:
            cell, base, length = origins[note[1]]
            line = int(note[2]) - base + 1
            where = f'{cell}:{line}' if 1 <= line <= length else str(cell)
            if messages:
                messages[-1] += f'\nNote: {note[4]} in submission {where}'
            continue
        message = diagnostic
        path, row, column = source, start, None
        site = re.fullmatch(r'(.+?):(\d+):(\d+): error: (.*)', diagnostic)
        flat = re.fullmatch(r'(.*?)line (\d+): (.*)', diagnostic)
        if site:
            path, row, column, message = site[1], int(site[2]), int(site[3]), site[4]
        elif flat:
            prefix, row, detail = flat[1], int(flat[2]), flat[3]
            name = detail if prefix == 'unknown identifier: ' else None
            message = f"Unknown identifier '{name}'" if name else prefix + detail
            if error.tool in ('cvmscan', 'cvmgen', 'cvmparse'):
                scanning = error.tool == 'cvmscan'
                position = token_position(Path(source).parent, error.output if scanning else tokens,
                                          row, name, scanning)
                if position:
                    path, row, column = position
                else:
                    row = 0
        index = row - start + skipped
        if path != source:
            messages.append(f'{path}:{row}:{column or 1}: {message}')
            continue
        if not skipped <= index < len(lines):
            # Recovery can consume a generated closing statement.
            fallback = fallback or message
            continue
        if file:
            message = f'{file}:{first + index}: {message}'
        elif len(lines) > 1:
            summary, dot, note = message.partition('. ')
            message = f'{summary} on line {index + 1}' + dot + note
        if (file or len(lines) > 1) and column and row <= len(generated):
            line = lines[index]
            column = input_column(generated[row-1], line, column)
            if column:
                message += excerpt(line, column)
        messages.append(message)
    if not messages:
        messages.append((f'{file}:{first + len(lines)-1}: ' if file else '') + fallback)
    return '\nError: '.join(messages)
