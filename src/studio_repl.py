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
