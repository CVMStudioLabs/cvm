"""BASIC editor syntax and starter programs for structured SDKs."""
import re

KEYWORDS = """AND AS CALL CASE CONST CONTINUE DIM DO DOUBLE ELSE ELSEIF END
EXIT EXPLICIT FIXED FOR FUNCTION GLOBAL IF INPUT INTEGER LET LOOP MOD NEXT
NOT OPTION OR PRINT RETURN SELECT STEP STRING SUB THEN TO UNTIL WEND WHILE XOR
ABS CDBL CFIX CINT COS DELAY_MS EOF EXP FILECLOSE FILEOPEN GPIO_CLEAR GPIO_GET
GPIO_READ GPIO_SET GPIO_TOGGLE HAL_AVAILABLE HAL_VERSION I2C_READ I2C_WRITE
INSTR LED_GREEN LEFT LEN LOG MID MILLIS OLED_INIT OLED_PAGE RAND READLINE
RIGHT SIN SPI_TRANSFER SQRT STR TMP102_READ UART_WRITE VAL WRITELINE""".split()

TOKENS = re.compile(
    r"(?P<comment>'[^\n]*|^[ \t]*REM\b[^\n]*)|"
    r'(?P<string>"(?:[^"\n]|"")*")|'
    r'(?P<keyword>\b(?:' + '|'.join(KEYWORDS) + r')\b)|'
    r'(?P<number>\b\d+(?:\.\d+!?)?)', re.I | re.M)

HELLO = 'PRINT "Hello, world!"\n'


def indentation(line, unit, previous=''):
    """Match closers to their opener, including manually aligned lines."""
    spaces = re.match(r'[ \t]*', line)[0]
    code = line.strip().upper()
    closer = re.match(r'(END IF|END SELECT|END FUNCTION|END SUB|END WHILE|NEXT|LOOP|WEND|ELSEIF|ELSE|CASE)\b', code)
    if closer:
        word = closer[1]
        opener = {'NEXT': 'FOR', 'LOOP': 'DO', 'WEND': 'WHILE',
                  'ELSEIF': 'IF', 'ELSE': 'IF', 'CASE': 'SELECT'}.get(word, word[4:])
        level = 0
        for row in reversed(previous.splitlines()):
            first = row.strip().upper().split()
            if not first:
                continue
            if first[0] == opener:
                if not level:
                    spaces = re.match(r'[ \t]*', row)[0] + (unit if word == 'CASE' else '')
                    line = spaces + line.lstrip()
                    break
                level -= 1
            elif (first[:2] == ['END', opener] or
                  first[0] == {'DO': 'LOOP', 'FOR': 'NEXT', 'WHILE': 'WEND'}.get(opener)):
                level += 1
    if re.match(r'(IF|ELSEIF|ELSE|FOR|WHILE|DO|SELECT|CASE|SUB|FUNCTION)\b', code):
        spaces += unit
    return line, spaces


def starters(template, sdk):
    """Return editable sources for the chosen project template."""
    if template == 'Blink LED':
        return [('blink.bas', (sdk/'examples/basic/blink.bas').read_bytes())]
    if template == 'Multi-file application':
        return [('main.bas', b'PRINT twice(21)\n'),
                ('twice.bas', b'FUNCTION twice(n)\n    RETURN 2 * n\nEND FUNCTION\n')]
    return [('main.bas', b'' if template == 'Empty project' else HELLO.encode())]
