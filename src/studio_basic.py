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


def indentation(line, unit):
    """Return the replacement line and the indentation for the next one."""
    spaces = re.match(r'[ \t]*', line)[0]
    code = line.strip().upper()
    if re.match(r'(END|NEXT|LOOP|WEND|ELSEIF|ELSE)\b', code) and spaces.endswith(unit):
        spaces = spaces[:-len(unit)]
        line = spaces + line.lstrip()
    if re.match(r'(IF|ELSEIF|ELSE|FOR|WHILE|DO|SELECT|SUB|FUNCTION)\b', code):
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
