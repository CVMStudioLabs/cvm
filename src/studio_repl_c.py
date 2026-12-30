"""C cell boundaries and external declarations. Semantics stay in cvmgen."""
import re


def pending(text):
    """Ignore braces and parentheses inside literals and block comments."""
    clean = re.sub(r'''"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'|/\*.*?\*/''', '', text, flags=re.S)
    signature = re.fullmatch(
        r'\s*(?:(?:const|static|unsigned|signed|short|long|int|char|double|float|void)\s+)+'
        r'\**\s*[A-Za-z_]\w*\s*\([^;{}]*\)\s*', clean)
    return (signature is not None or '/*' in clean or clean.count('{') > clean.count('}') or
            clean.count('(') > clean.count(')') or clean.rstrip().endswith(("\\", "=")))


def split(text, names, spec=None):
    """Return file-scope definitions and the body executed exactly once."""
    declaration = re.fullmatch(
        r'((?:(?:const|volatile|unsigned|signed|short|long|int|char|double|float|void)\s+)+\**\s*)'
        r'([A-Za-z_]\w*)\s*(.*)', text, re.S)
    if text.startswith('#'):
        names[text] = text
        return '', ''
    if declaration:
        kind, name, rest = declaration.groups()
        if name in names or name == 'main':
            raise ValueError('Duplicate or reserved name ' + name)
        if rest.startswith('(') and '{' in rest:
            names[name] = text.split('{', 1)[0].strip() + ';'
            return text, ''
        m = re.fullmatch(r'(\s*(?:\[[^]]*\]\s*)*)(?:=\s*(.*))?;', rest, re.S)
        if not m:
            raise ValueError('Enter one declaration ending in ; or a function definition')
        variable = kind + name + m[1]
        names[name] = 'extern ' + variable + ';'
        if m[2] and not m[1] and 'const' not in kind:
            return variable + ';', name + ' = ' + m[2] + ';'
        return text, ''
    if text.endswith((';', '}')):
        return '', text
    if spec:
        return '', 'printf("' + spec + '\\n", (' + text + '));'
    return '', '__cvm_display((' + text + '));'


def compile_cell(session, text, entry, names):
    header = '\n'.join(['#include <stdio.h>', *names.values()])
    definition, body = split(text, names)
    session.declaration = bool(definition) or text.startswith("#")
    source = session.path/(entry+'.c')
    if text.startswith('#'):
        definition = text
    start = header.count('\n') + (2 if definition and not body else 4)
    session.origin = (source.as_posix(), start)
    source.write_text(f'{header}\n{definition}\nint {entry}(void) {{\n{body}\nreturn 0;\n}}\n',
                      encoding='utf-8')
    locations = (session.path/'locations').as_posix()
    pp = session.stage('cvmpp', source.as_posix(), (session.sdk/'include').as_posix(), locations)
    session.tokens = session.stage('cvmscan', data=pp)
    tree = session.stage('cvmparse', '-g', '--link-locations', '--locations', locations, data=session.tokens)
    obj = session.stage('cvmgen', '--repl', '-g', '-O0', data=tree)
    marker = re.compile(rb'^REPL-FORMAT (%[gud])\r?\n', re.M)
    match = marker.search(obj)
    session.pending_unit = match[1].decode() if match else None
    return marker.sub(b'', obj)
