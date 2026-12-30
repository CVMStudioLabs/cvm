"""Bounded, read-only expression grammar for paused VM words."""
from difflib import get_close_matches
import operator
import re

MASK = 0xffffffff
C = {'||': 1, '&&': 2, '|': 3, '^': 4, '&': 5, '==': 6, '!=': 6,
     '<': 7, '>': 7, '<=': 7, '>=': 7, '<<': 8, '>>': 8,
     '+': 9, '-': 9, '*': 10, '/': 10, '%': 10}
BASIC = {'or': 1, 'xor': 2, 'and': 3, '=': 4, '<>': 4, '<': 4,
         '>': 4, '>=': 4, '<=': 4, '+': 5, '-': 5, '*': 6, '/': 6, 'mod': 6}
COMPARE = {'=': operator.eq, '==': operator.eq, '!=': operator.ne, '<>': operator.ne,
           '>': operator.gt, '<': operator.lt, '>=': operator.ge, '<=': operator.le}
BINARY = {'+': operator.add, '-': operator.sub, '*': operator.mul, '&': operator.and_,
          '|': operator.or_, '^': operator.xor}
TOKEN = re.compile(r'(?:0[xX][\da-fA-F]+|\d+)(?:[uU][lL]?|[lL][uU]?)?|[a-zA-Z_]\w*|<<|>>|<=|>=|<>|==|!=|&&|\|\||\S')
INVALID = 'Enter a short read-only integer expression using :locals. Calls and assignments are unavailable.'


class Unsigned(int):
    """Keep the C type even for values below INT_MAX."""


def word(value, unsigned=False):
    value &= MASK
    if unsigned:
        return Unsigned(value)
    return value if value < 2**31 else value - 2**32


def combine(a, op, b):
    unsigned = isinstance(a, Unsigned)
    if op in ('<<', '>>'):
        if not 0 <= b < 32:
            raise ValueError('Shift count must be 0 through 31.')
        return word(a << b if op == '<<' else a >> b, unsigned)
    if unsigned or isinstance(b, Unsigned):
        a, b, unsigned = a & MASK, b & MASK, True
    if op in COMPARE:
        return int(COMPARE[op](a, b))
    if op in ('and', '&&', 'or', '||', 'xor'):
        return int({'and': operator.and_, 'or': operator.or_, 'xor': operator.xor,
                    '&&': operator.and_, '||': operator.or_}[op](bool(a), bool(b)))
    if op in BINARY:
        return word(BINARY[op](a, b), unsigned)
    if not b:
        raise ValueError('Division by zero')
    q = abs(a) // abs(b)
    if (a < 0) != (b < 0):
        q = -q
    return word(q if op == '/' else a - q*b, unsigned)


def inspect_integer(text, values, basic=False, unavailable=()):
    """Parse both sides of short circuits, without evaluating skipped arithmetic."""
    if len(text) > 256 or '++' in text or '--' in text:
        raise ValueError(INVALID)
    if not basic and text.rstrip().endswith(';'):
        text = text.rstrip()[:-1]
    tokens = TOKEN.findall(text.lower() if basic else text) + ['', '']
    if not basic and '=' in tokens:
        raise ValueError("Paused evaluation is read-only. Use == to compare or Continue before assigning.")
    if ';' in tokens:
        raise ValueError("Enter one read-only expression. Only C accepts a trailing semicolon.")
    ranks = BASIC if basic else C
    pos = 0

    def parse(minimum=1, live=True):
        nonlocal pos
        token = tokens[pos]
        pos += 1
        if token.isidentifier() and token not in ranks and not (basic and token == 'not') and tokens[pos] == '(':
            raise ValueError('Paused evaluation is read-only. Continue before calling a function.')
        if token == '(':
            left = parse(1, live)
            if tokens[pos] != ')':
                raise ValueError(INVALID)
            pos += 1
        elif token in (('+', '-', 'not') if basic else ('+', '-', '~', '!')):
            v = parse(4 if token == 'not' else 11, live)
            left = (int(not v) if token in ('!', 'not') else
                    word({'+': v, '-': -v, '~': ~v}[token], isinstance(v, Unsigned)))
        elif token in values:
            left = values[token]
        elif token in unavailable:
            raise ValueError(f"Global '{token}' needs GWORD1 while paused. "
                             "Continue and enter its name, or see Session → Pico 2 firmware instructions.")
        elif token.isidentifier():
            similar = get_close_matches(token, values, n=1)
            hint = f"Did you mean '{similar[0]}'?" if similar else 'Use :locals to see live names.'
            raise ValueError(f"Unknown name '{token}' while paused. {hint}")
        elif token and token[0].isdigit():
            if basic and not token.isdecimal():
                raise ValueError(INVALID)
            digits = token.rstrip('uUlL')
            base = 16 if digits.lower().startswith('0x') else 8 if not basic and digits.startswith('0') else 10
            n = int(digits, base)
            if n > MASK:
                raise ValueError('Expected a 32-bit word.')
            # Match gen.c eval() for all C bases. BASIC literals stay signed.
            left = word(n, not basic and (n >= 2**31 or "u" in token.lower()))
        else:
            raise ValueError(INVALID)
        while ranks.get(tokens[pos], 0) >= minimum:
            op = tokens[pos]
            pos += 1
            skip = (op == '&&' and not left) or (op == '||' and bool(left))
            right = parse(ranks[op]+1, live and not skip)
            left = combine(left, op, right) if live else 0
        return left

    value = parse()
    if tokens[pos]:
        raise ValueError(INVALID)
    return value
