/** @file Private BASIC expression routines. */
static int expression(int precedence, int depth);
#include "arrays.h"

#include "intrinsics.h"

#include "devices.h"
static int atom(int depth) {
  int args[LIMIT], n = 0, col, i;
  Word value = 0, digit;
  char name[64];
  if (take('"'))
    return quoted();
  if (take('(')) {
    i = expression(0, depth + 1);
    need(')');
    return i;
  }
  if (word("not")) {
    i = expression(3, depth + 1);
    return result(EQ, condition(i), result(IMM, 0, 0));
  }
  if (take('-')) {
    i = expression(7, depth + 1);
    if (types[i] == STRING)
      fail("expected number");
    if (types[i])
      return numeric(SUB, result(IMM, 0, 0), i);
    return result(SUB, result(IMM, 0, 0), i);
  }
  if (isdigit((unsigned char)*cursor)) {
    BasicToken token = basic_token(cursor);
    do {
      digit = *cursor++ - '0';
      if (value > ((Word)-1 - digit) / 10)
        fail("integer out of range");
      value = value * 10 + digit;
    } while (isdigit((unsigned char)*cursor));
    if (*cursor == '.') {
      char decimal[256];
      int length, r;
      cursor = token.end;
      length = (int)(cursor - token.start);
      if (length > 255)
        fail("decimal too long");
      memcpy(decimal, token.start, length);
      decimal[length] = 0;
      r = literal(decimal);
      if (take('!'))
        return typed(call("fx_from_string", 0, &r, 1), FIXED);
      return real_value(result(IMM, 0, 0), r);
    }
    return result(IMM, value, 0);
  }
  col = (int)(cursor - line) + 1;
  identifier(name);
  i = slot(name);
  if (i >= 0 && dimensions[i]) {
    need('(');
    return result(LOAD, element(i, depth), 4);
  }
  take('$');
  if (take('(')) {
    if (!take(')')) {
      do {
        if (n == LIMIT)
          fail("too many arguments");
        args[n++] = expression(0, depth + 1);
      } while (take(','));
      need(')');
    }
    if (!strcmp(name, "cint") || !strcmp(name, "cdbl") ||
        !strcmp(name, "cfix")) {
      if (n != 1)
        fail("expected one argument");
      return convert(args[0], name[1] == 'i'   ? INTEGER
                              : name[1] == 'd' ? REAL
                                               : FIXED);
    }
    i = peripheral(name, args, n);
    if (i >= 0)
      return i;
    if (device_call(name))
      return invoke_device(device_call(name), args, n);
    i = library_call(name, args, n);
    if (i >= 0)
      return i;
    i = text_call(name, args, n);
    if (i >= 0)
      return i;
    signature(name, n, 0);
    arity_record(name, n, col);
    return call(name, col, args, n);
  }
  i = slot(name);
  if (i < 0) {
    static const struct {
      const char *name;
      int value;
    } constants[] = {{"tmp102_error", 32768},
                     {"gfx_on", 1},
                     {"gfx_off", 0},
                     {"gfx_regular", 0},
                     {"gfx_small", 1},
                     {"cvm_i2c_ok", CVM_I2C_OK},
                     {"cvm_i2c_unavailable", CVM_I2C_UNAVAILABLE},
                     {"cvm_i2c_absent", CVM_I2C_ABSENT},
                     {"cvm_i2c_rejected", CVM_I2C_REJECTED},
                     {"cvm_i2c_timeout", CVM_I2C_TIMEOUT},
                     {"cvm_i2c_range", CVM_I2C_RANGE},
                     {NULL, 0}};
    int j;
    for (j = 0; constants[j].name; j++)
      if (!strcmp(name, constants[j].name))
        return result(IMM, constants[j].value, 0);
  }
  if (i < 0 && !strcmp(name, "cvm_oled_address"))
    return result(IMM, oled_address, 0);
  if (i < 0 && (!strcmp(name, "led_green") || !strcmp(name, "led_user")))
    return result(IMM, CVM_LED_GREEN, 0);
  if (i < 0 && !strcmp(name, "button_user"))
    return result(IMM, CVM_BUTTON_USER, 0);
  if (i < 0 && global_index(name) >= 0)
    return result(LOAD, global_address(global_index(name)), 4);
  if (i < 0) {
    cursor = line + col - 1;
    undefined_name(name);
  }
  return typed(read_local(i), kinds[i]);
}
static int expression(int precedence, int depth) {
  int a, b, op, rank, swap;
  char *save;
  if (depth > 64)
    fail("expression too deep");
  a = atom(depth);
  for (;;) {
    save = cursor;
    swap = 0;
    rank = 4;
    if (word("or")) {
      op = OR;
      rank = 1;
    } else if (word("xor")) {
      op = XOR;
      rank = 2;
    } else if (word("and")) {
      op = AND;
      rank = 3;
    } else if (take('='))
      op = EQ;
    else if (take('<'))
      op = take('>') ? NE : take('=') ? SLE : SLT;
    else if (take('>')) {
      swap = 1;
      op = take('=') ? SLE : SLT;
    } else if (take('+')) {
      op = ADD;
      rank = 5;
    } else if (take('-')) {
      op = SUB;
      rank = 5;
    } else if (take('*')) {
      op = MUL;
      rank = 6;
    } else if (take('/')) {
      op = SDIV;
      rank = 6;
    } else if (word("mod")) {
      op = SREM;
      rank = 6;
    } else
      return a;
    if (rank <= precedence) {
      cursor = save;
      return a;
    }
    b = expression(rank, depth + 1);
    if (types[a] == STRING || types[b] == STRING) {
      int args[2];
      if (types[a] != types[b])
        fail("mixed string and number");
      if (op == ADD) {
        a = join(a, b);
        continue;
      }
      if (rank != 4)
        fail("invalid string operator");
      args[0] = a;
      args[1] = b;
      a = call("strcmp", 0, args, 2);
      b = result(IMM, 0, 0);
    }
    if (types[a] || types[b]) {
      if (rank < 4)
        fail("logical operators require integers");
      a = swap ? numeric(op, b, a) : numeric(op, a, b);
      continue;
    }
    if (rank < 4) {
      a = result(NE, a, result(IMM, 0, 0));
      b = result(NE, b, result(IMM, 0, 0));
    }
    a = swap ? result(op, b, a) : result(op, a, b);
  }
}
