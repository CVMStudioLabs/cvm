/** @file
 * @brief Integer BASIC front end for the shared CVM register IR.
 *
 * A function owns a fresh set of register bindings. LET rebinds a name
 * after its right side has been evaluated. No C syntax tree is involved.
 */
#include "cvm_ir.h"
#include "tool_version.h"
#include <ctype.h>
#include <stdlib.h>

#define LIMIT 128
static char line[4096], *cursor, *path;
static int row, debug, compact = 1, level = -1, sites = 1;
static Record *first, **tail = &first, *entry;
static int registers, variables, returned, functions, uses_print;
static char names[LIMIT][64];
static int slots[LIMIT], ids[LIMIT], next_id;

static void fail(const char *message) {
  fprintf(stderr, "%s:%d:%d: error: %s\n", path, row, (int)(cursor - line) + 1,
          message);
  exit(1);
}
static void spaces(void) {
  while (isspace((unsigned char)*cursor))
    ++cursor;
}
static int take(char c) {
  spaces();
  if (*cursor != c)
    return 0;
  ++cursor;
  return 1;
}
static void need(char c) {
  if (!take(c))
    fail("expected punctuation");
}
static void identifier(char *name) {
  int n = 0;
  spaces();
  if (!isalpha((unsigned char)*cursor) && *cursor != '_')
    fail("expected identifier");
  while (isalnum((unsigned char)*cursor) || *cursor == '_') {
    if (n == 63)
      fail("identifier exceeds 63 characters");
    name[n++] = (char)tolower((unsigned char)*cursor++);
  }
  name[n] = 0;
}
static int slot(char *name) {
  int i;
  for (i = 0; i < variables; ++i)
    if (!strcmp(names[i], name))
      return i;
  return -1;
}
static void bind_name(char *name, int reg, int parameter) {
  int i = slot(name);
  if (i < 0) {
    if (variables == LIMIT)
      fail("too many variables");
    i = variables++;
    ids[i] = 0;
    strcpy(names[i], name);
  } else if (parameter)
    fail("duplicate parameter");
  slots[i] = reg;
}
static Record *emit(int op, int a, Word b, Word c, const char *label, int col) {
  Record *r = calloc(1, sizeof *r);
  if (!r)
    fail("out of memory");
  *tail = r;
  tail = &r->next;
  r->op = op;
  r->a = a;
  r->b = b;
  r->c = c;
  r->file = path;
  r->line = row;
  if (col && sites) {
    r->path = path;
    r->row = row;
    r->column = col;
  }
  r->label = "-";
  if (label) {
    r->label = malloc(strlen(label) + 1);
    if (!r->label)
      fail("out of memory");
    strcpy(r->label, label);
  }
  return r;
}
static int result(int op, Word b, Word c) {
  if ((unsigned)registers >= MAX_REGS)
    fail("function too large");
  emit(op, registers, b, c, NULL, 0);
  return registers++;
}
/** Mirror BASIC bindings into stable frame slots for the source debugger. */
static void expose(int index, int parameter) {
  char record[128];
  int offset, address;
  if (!debug)
    return;
  offset = 8 + index * 4; /* Keep the first word for PRINT. */
  if (!ids[index]) {
    ids[index] = ++next_id;
    sprintf(record, "V %d %c 1 %d %s", offset, parameter ? 'p' : 'l',
            ids[index], names[index]);
    emit(DEBUG_RECORD, 0, 0, 0, record, 0);
    if (parameter) {
      sprintf(record, "A %d %d", ids[index], index);
      emit(DEBUG_RECORD, 0, 0, 0, record, 0);
    }
    entry->c = offset;
  }
  address = result(LOCAL, offset, 0);
  emit(STORE, slots[index], address, 4, NULL, 0);
}
static int address_of(const char *name, int col) {
  if ((unsigned)registers >= MAX_REGS)
    fail("function too large");
  emit(IMM, registers, 0, 0, name, col);
  return registers++;
}
/** Evaluate all arguments before emitting PUSH so nested calls remain isolated.
 */
static int call(char *name, int col, int *args, int count) {
  int i, address = address_of(name, col);
  for (i = 0; i < count; ++i)
    emit(PUSH, args[i], 0, 0, NULL, 0);
  return result(CALL, address, 0);
}
static int expression(int precedence, int depth);
static int atom(int depth) {
  int args[LIMIT], n = 0, col, i;
  Word value = 0, digit;
  char name[64];
  if (take('(')) {
    i = expression(0, depth + 1);
    need(')');
    return i;
  }
  if (take('-')) {
    i = expression(3, depth + 1);
    return result(SUB, result(IMM, 0, 0), i);
  }
  if (isdigit((unsigned char)*cursor)) {
    do {
      digit = *cursor++ - '0';
      if (value > ((Word)-1 - digit) / 10)
        fail("integer out of range");
      value = value * 10 + digit;
    } while (isdigit((unsigned char)*cursor));
    return result(IMM, value, 0);
  }
  col = (int)(cursor - line) + 1;
  identifier(name);
  if (take('(')) {
    if (!take(')')) {
      do {
        if (n == LIMIT)
          fail("too many arguments");
        args[n++] = expression(0, depth + 1);
      } while (take(','));
      need(')');
    }
    return call(name, col, args, n);
  }
  i = slot(name);
  if (i < 0)
    fail("undefined variable");
  return slots[i];
}
static int expression(int precedence, int depth) {
  int a, b, op, rank;
  if (depth > 64)
    fail("expression too deep");
  a = atom(depth);
  for (;;) {
    spaces();
    switch (*cursor) {
    case '+':
      op = ADD;
      rank = 1;
      break;
    case '-':
      op = SUB;
      rank = 1;
      break;
    case '*':
      op = MUL;
      rank = 2;
      break;
    case '/':
      op = SDIV;
      rank = 2;
      break;
    default:
      return a;
    }
    if (rank <= precedence)
      return a;
    ++cursor;
    b = expression(rank, depth + 1);
    a = result(op, a, b);
  }
}
static void statement(void) {
  char keyword[64], name[64], parameter[64];
  int col, args[2], value;
  Record *label;
  spaces();
  if (!*cursor || *cursor == '\'')
    return;
  identifier(keyword);
  spaces();
  col = (int)(cursor - line) + 1;
  if (!strcmp(keyword, "rem"))
    return;
  if (!entry) {
    if (strcmp(keyword, "function"))
      fail("expected FUNCTION");
    identifier(name);
    need('(');
    registers = variables = returned = 0;
    if (!take(')')) {
      do {
        identifier(parameter);
        bind_name(parameter, registers++, 1);
      } while (take(','));
      need(')');
    }
    if (!strcmp(name, "main") && registers)
      fail("MAIN takes no arguments");
    label = emit(LABEL, 0, 0, 0, name, col);
    entry = emit(ENTER, 0, registers, 0, NULL, 0);
    entry->function = label->label;
    for (value = 0; value < variables; ++value)
      expose(value, 1);
  } else if (!strcmp(keyword, "end")) {
    identifier(name);
    if (strcmp(name, "function") || !returned)
      fail("expected RETURN before END FUNCTION");
    if (debug) {
      char record[40];
      for (value = 0; value < variables; ++value) {
        sprintf(record, "E %d", ids[value]);
        emit(DEBUG_RECORD, 0, 0, 0, record, 0);
      }
    }
    entry->a = registers;
    if (level)
      cvm_ir_optimize(entry, registers, compact);
    entry = NULL;
    ++functions;
  } else if (returned)
    fail("expected END FUNCTION");
  else if (!strcmp(keyword, "let")) {
    identifier(name);
    need('=');
    value = expression(0, 0);
    bind_name(name, value, 0);
    expose(slot(name), 0);
  } else if (!strcmp(keyword, "return")) {
    value = expression(0, 0);
    emit(RET, value, 0, 0, NULL, 0);
    returned = 1;
  } else if (!strcmp(keyword, "print")) {
    /* CVM variadic arguments occupy consecutive words in caller memory. */
    value = expression(0, 0);
    uses_print = 1;
    if (!entry->c)
      entry->c = 4;
    args[0] = address_of(".basic_number", 0);
    args[1] = result(LOCAL, 4, 0);
    emit(STORE, value, args[1], 4, NULL, 0);
    call("printf", col, args, 2);
  } else
    fail("expected LET, PRINT, RETURN or END FUNCTION");
  spaces();
  if (*cursor && *cursor != '\'')
    fail("unexpected text");
}
int main(int argc, char **argv) {
  int i, c, n = 0;
  FILE *input;
  if (version_requested(argc, argv))
    return 0;
  for (i = 1; i < argc - 1; ++i) {
    if (!strcmp(argv[i], "-g"))
      debug = 1;
    else if (!strcmp(argv[i], "-fno-link-locations"))
      sites = 0;
    else if (!strcmp(argv[i], "-mcvm1") || !strcmp(argv[i], "-mcvm2"))
      compact = !strcmp(argv[i], "-mcvm2");
    else if (!strcmp(argv[i], "-O0") || !strcmp(argv[i], "-O1") ||
             !strcmp(argv[i], "-O2"))
      level = argv[i][2] - '0';
    else
      break;
  }
  if (i != argc - 1 || (debug && level > 1)) {
    fputs("usage: cvmbasic [-g] [-O0|-O1|-O2] [-mcvm1|-mcvm2] file.bas\n",
          stderr);
    return 1;
  }
  if (level < 0)
    level = !debug;
  path = argv[i];
  if (strlen(path) > 4000 || strpbrk(path, "\n\r"))
    return 1;
  input = fopen(path, "r");
  if (!input) {
    perror(path);
    return 1;
  }
  row = 1;
  cursor = line;
  while ((c = getc(input)) != EOF) {
    if (!c || n == (int)sizeof(line) - 1)
      fail("invalid or oversized source line");
    if (c != '\n') {
      line[n++] = (char)c;
      continue;
    }
    line[n] = 0;
    statement();
    cursor = line;
    ++row;
    n = 0;
  }
  if (ferror(input))
    fail("read error");
  fclose(input);
  line[n] = 0;
  statement();
  if (entry || !functions)
    fail("expected complete function");
  puts(compact ? "CVO2" : "CVO1");
  if (debug)
    puts("G T 1 i 4 0 0");
  if (uses_print)
    puts("D .basic_number 4\nB 0 37\nB 1 100\nB 2 10");
  return cvm_ir_write(stdout, first, debug);
}
