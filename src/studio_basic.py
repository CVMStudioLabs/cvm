"""BASIC editor syntax and starter programs for structured SDKs."""
import re

KEYWORDS = """AND AS CALL CASE CONST CONTINUE DIM DO DOUBLE ELSE ELSEIF END
EXIT EXPLICIT FIXED FOR FUNCTION GLOBAL IF INPUT INTEGER LET LOOP MOD NEXT
NOT OPTION OR PRINT RETURN SELECT STEP STRING SUB THEN TO UNTIL WEND WHILE XOR
ABS CDBL CFIX CINT COS DELAY_MS EOF EXP FILECLOSE FILEOPEN GPIO_CLEAR GPIO_GET
GPIO_READ GPIO_SET GPIO_TOGGLE HAL_AVAILABLE HAL_VERSION I2C_READ I2C_WRITE
INSTR LED_GREEN LEFT LEN LOG MID MILLIS OLED_INIT OLED_PAGE RAND READLINE
TMP102_ERROR TMP102_AVAILABLE TMP102_CELSIUS CVM_I2C_OK CVM_I2C_UNAVAILABLE
CVM_I2C_ABSENT CVM_I2C_REJECTED CVM_I2C_TIMEOUT CVM_I2C_RANGE
RIGHT SIN SPI_TRANSFER SQRT STR TMP102_READ UART_WRITE VAL WRITELINE""".split()

GRAPHICS = {
    'GFX_ERROR': 'GFX_ERROR(status)',
    'GFX_BEGIN': 'GFX_BEGIN(address)',
    'GFX_CLEAR': 'GFX_CLEAR()',
    'GFX_SHOW': 'GFX_SHOW()',
    'GFX_PIXEL': 'GFX_PIXEL(x, y, color)',
    'GFX_LINE': 'GFX_LINE(x, y, x2, y2, color)',
    'GFX_RECT': 'GFX_RECT(x, y, width, height, color)',
    'GFX_FILL_RECT': 'GFX_FILL_RECT(x, y, width, height, color)',
    'GFX_CIRCLE': 'GFX_CIRCLE(x, y, radius, color)',
    'GFX_FILL_CIRCLE': 'GFX_FILL_CIRCLE(x, y, radius, color)',
    'GFX_FONT': 'GFX_FONT(font)',
    'GFX_TEXT': 'GFX_TEXT(x, y, text, scale, color)',
    'GFX_BITMAP': 'GFX_BITMAP(x, y, width, height, hex, color)',
}
KEYWORDS.extend(GRAPHICS)
KEYWORDS.extend(('CVM_OLED_ADDRESS', 'GFX_ON', 'GFX_OFF', 'GFX_REGULAR', 'GFX_SMALL'))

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
    if template == 'TMP102 thermometer':
        return [('thermometer.bas', (sdk/'examples/basic/thermometer.bas').read_bytes())]
    if template == 'Blink LED':
        return [('blink.bas', (sdk/'examples/basic/blink.bas').read_bytes())]
    if template == 'Multi-file application':
        return [('main.bas', b'PRINT twice(21)\n'),
                ('twice.bas', b'FUNCTION twice(n)\n    RETURN 2 * n\nEND FUNCTION\n')]
    return [('main.bas', b'' if template == 'Empty project' else HELLO.encode())]


ROUTINE = re.compile(r'^[ \t]*(?:FUNCTION|SUB)[ \t]+(\w+)[ \t]*\(([^)\n]*)\)', re.I | re.M)
SIGNATURES = {
    'MID': 'MID$(text, start [, length])', 'LEFT': 'LEFT$(text, length)',
    'RIGHT': 'RIGHT$(text, length)', 'LEN': 'LEN(text)', 'INSTR': 'INSTR(text, part)',
    'VAL': 'VAL(text)', 'STR': 'STR$(integer)', 'FILEOPEN': 'FILEOPEN(slot, path, mode)',
    'WRITELINE': 'WRITELINE(slot, text)', 'READLINE': 'READLINE$(slot)',
    'GPIO_TOGGLE': 'GPIO_TOGGLE(device)', 'GPIO_GET': 'GPIO_GET(device)',
    'OLED_PAGE': 'OLED_PAGE(page, column, bytes)', 'OLED_INIT': 'OLED_INIT(address)',
    'TMP102_AVAILABLE': 'TMP102_AVAILABLE()', 'TMP102_CELSIUS': 'TMP102_CELSIUS()',
    'TMP102_READ': 'TMP102_READ()', 'DELAY_MS': 'DELAY_MS milliseconds',
    'I2C_READ': 'I2C_READ(address, register)', 'I2C_WRITE': 'I2C_WRITE address, register, byte',
    'HAL_AVAILABLE': 'HAL_AVAILABLE(service, device)',
}
SIGNATURES.update(GRAPHICS)
for name in 'ABS CDBL CFIX CINT COS EXP LOG SIN SQRT'.split():
    SIGNATURES[name] = name + '(number)'
for name in 'EOF FILECLOSE'.split():
    SIGNATURES[name] = name + '(slot)'
for name in 'MILLIS RAND GPIO_READ HAL_VERSION'.split():
    SIGNATURES[name] = name + '()'
for name in 'SPI_TRANSFER UART_WRITE GPIO_SET GPIO_CLEAR'.split():
    SIGNATURES[name] = name + '(value)'


def code_only(text):
    """Mask comments and quoted text without changing source coordinates."""
    return TOKENS.sub(lambda m: ' ' * len(m[0]) if m.lastgroup in ('comment', 'string')
                      else m[0], text)


def required_devices(buffers):
    """Inspect the editor snapshot, ignoring quoted text and comments."""
    devices = set()
    for buf in buffers:
        if buf.path.suffix == '.bas':
            for name in re.findall(r'\b(\w+)\s*\(', code_only(buf.text).upper()):
                if name in GRAPHICS or name in ('OLED_PAGE', 'OLED_INIT'):
                    devices.add('ssd1306')
                elif name in ('TMP102_READ', 'TMP102_AVAILABLE', 'TMP102_CELSIUS'):
                    devices.add('tmp102')
    return devices


def completions(buffers, prefix):
    """Prefer project spellings and compare identifiers without regard to case."""
    words = {w.lower(): w for w in KEYWORDS}
    for buf in buffers:
        if buf.path.suffix == '.bas':
            for word in re.findall(r'\b[A-Za-z_]\w*', code_only(buf.text)):
                words.setdefault(word.lower(), word)
            for match in ROUTINE.finditer(code_only(buf.text)):
                words[match[1].lower()] = match[1]
    return {word for key, word in words.items() if key.startswith(prefix.lower())
            and key != prefix.lower()}
