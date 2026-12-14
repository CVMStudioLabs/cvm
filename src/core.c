#include "cvm.h"
#include "isa.h"

#define SIGN 0x80000000u
static Word readword(const unsigned char *p) {
  return (Word)p[0] | ((Word)p[1] << 8) | ((Word)p[2] << 16) |
         ((Word)p[3] << 24);
}
static Word calculate(Word op, Word x, Word y) {
  switch (op) {
  case ADD:
    return x + y;
  case SUB:
    return x - y;
  case MUL:
    return x * y;
  case AND:
    return x & y;
  case OR:
    return x | y;
  case XOR:
    return x ^ y;
  case EQ:
    return x == y;
  case NE:
    return x != y;
  case ULT:
    return x < y;
  case ULE:
    return x <= y;
  case SLT:
    return (x ^ SIGN) < (y ^ SIGN);
  case SLE:
    return (x ^ SIGN) <= (y ^ SIGN);
  case SHL:
  case SHR:
  case SAR:

    if (op == SHL)
      return x << y;
    if (op == SHR || x < 0x80000000u)
      return x >> y;
    return ~(~x >> y);
  default:

    if (op == UDIV)
      return x / y;
    if (op == UREM)
      return x % y;
    {
      Word ax = x & SIGN ? 0u - x : x, ay = y & SIGN ? 0u - y : y;
      Word r = op == SDIV ? ax / ay : ax % ay;
      return ((op == SDIV ? x ^ y : x) & SIGN) ? 0u - r : r;
    }
  }
}

#define trap(s) return (s)
#define CHECK(i)                                                               \
  if ((i) >= count)                                                            \
  return "invalid register"
#define R(i) regs[base + (i)]
#define RANGE(x, n)                                                            \
  if (!(x) || (x) > vm->memory_size || (n) > vm->memory_size - (x))            \
  return "invalid memory access"
const char *cvm_run(Cvm *vm, const unsigned char *image, size_t length) {
  Word pc, data, size, sp, base = 0, count = 0, depth = 0, nargs = 0;
  Word op, a, b, c, i, value;
  Word *regs = vm->regs;
  unsigned char *mem = vm->memory;
  const unsigned char *p;
  Frame *f;
  int entering = 1;
  if (length < 16 || image[0] != 'C' || image[1] != 'V' || image[2] != 'M' ||
      image[3] != '1')
    return "bad magic";
  pc = readword(image + 4);
  sp = data = readword(image + 8);
  size = readword(image + 12);
  if (data < 16 || data > vm->memory_size || data > length - 16 ||
      size > MAX_CODE || (length - 16 - data) != size * 16)
    return "invalid image size";
  for (i = 0; i < data; i++)
    mem[i] = image[16 + i];
  for (;;) {
    if (pc >= size)
      trap("invalid instruction address");
    p = image + 16 + data + 16 * pc++;
    op = readword(p);
    a = readword(p + 4);
    b = readword(p + 8);
    c = readword(p + 12);
    if (entering != (op == ENTER))
      trap("invalid function entry");
    if (op >= ADD && op <= SLE) {
      CHECK(a);
      CHECK(b);
      CHECK(c);
      if (op >= SHL && op <= SAR && R(c) >= 32)
        return "invalid shift";
      if (op >= UDIV && op <= SREM && !R(c))
        return "division by zero";
      R(a) = calculate(op, R(b), R(c));
      continue;
    }
    if (op != ENTER && op != JMP) {
      CHECK(a);
    }
    if (op == MOV || op == LOAD || op == STORE || op == CALL || op == OUT ||
        op == PUTS || op == COPY || op == FILL) {
      CHECK(b);
    }
    if (op == COPY || op == FILL) {
      CHECK(c);
      RANGE(R(a), R(c));
    }
    switch (op) {
    case ENTER:
      if (b != nargs || a < b || !a)
        trap("invalid argument count");
      if (a > vm->register_count - base || c > vm->memory_size - sp)
        trap("stack exhausted");
      count = a;

      for (i = b; i < a; i++)
        R(i) = 0;
      sp += c;
      nargs = 0;
      entering = 0;
      break;
    case IMM:
      R(a) = b;
      break;
    case MOV:
      R(a) = R(b);
      break;
    case LOCAL:
      if (b > sp)
        trap("invalid local");
      R(a) = sp - b;
      break;
    case LOAD:
    case STORE: {
      if (c != 1 && c != 2 && c != 4)
        trap("invalid width");
      RANGE(R(b), c);
      value = 0;
      if (op == LOAD) {
        for (i = 0; i < c; i++)
          value |= (Word)mem[R(b) + i] << (8 * i);
        R(a) = value;
      } else
        for (i = 0; i < c; i++)
          mem[R(b) + i] = (unsigned char)(R(a) >> (8 * i));
      break;
    }
    case COPY:
      RANGE(R(b), R(c));
      if (R(a) < R(b)) {
        for (i = 0; i < R(c); i++)
          mem[R(a) + i] = mem[R(b) + i];
      } else {
        for (i = R(c); i > 0; i--)
          mem[R(a) + i - 1] = mem[R(b) + i - 1];
      }
      break;
    case FILL:
      for (i = 0; i < R(c); i++)
        mem[R(a) + i] = (unsigned char)R(b);
      break;
    case JMP:
      pc = a;
      break;
    case JNZ:
      if (R(a))
        pc = b;
      break;
    case PUSH:
      if (nargs >= vm->register_count - base - count)
        trap("too many arguments");
      regs[base + count + nargs++] = R(a);
      break;
    case CALL:
      if (depth >= vm->frame_count)
        trap("call stack exhausted");
      f = &vm->frames[depth++];
      f->pc = pc;
      f->base = base;
      f->count = count;
      f->sp = sp;
      f->dest = a;
      pc = R(b);
      base += count;
      entering = 1;
      break;
    case RET: {
      Word result = R(a);
      if (nargs)
        trap("unused arguments");
      if (!depth) {
        vm->result = result;
        return NULL;
      }
      f = &vm->frames[--depth];
      pc = f->pc;
      base = f->base;
      count = f->count;
      sp = f->sp;
      R(f->dest) = result;
      break;
    }
    case OUT:
      R(a) = !vm->output || vm->output((int)(R(b) & 255), vm->context) < 0
                 ? (Word)-1
                 : R(b) & 255;
      break;
    case IN: {
      int ch = vm->input ? vm->input(vm->context) : -1;
      R(a) = ch < 0 ? (Word)-1 : (Word)ch;
      break;
    }
    case PUTS: {
      i = R(b);
      RANGE(i, 1);
      for (value = i; value < vm->memory_size && mem[value]; value++) {
      }
      if (value == vm->memory_size)
        return "unterminated string";
      value = 0;
      if (!vm->output)
        value = (Word)-1;
      else {
        while (mem[i])
          if (vm->output(mem[i++], vm->context) < 0) {
            value = (Word)-1;
            break;
          }
        if (!value && vm->output('\n', vm->context) < 0)
          value = (Word)-1;
      }
      R(a) = value;
      break;
    }
    default:
      return "unknown opcode";
    }
  }
}
