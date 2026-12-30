/** @file
 * @brief Shared interpreter for continuous, stepping and profiling builds.
 */
#include "cvm.h"
#include "isa.h"

#include "alu.h"
#ifdef CVM_STEP
#include "debug.h"
#endif
#ifdef CVM_PROFILE
#include "profile.h"
static void increment(unsigned long *p) {
  if (*p != ULONG_MAX)
    ++*p;
}
static void peak(Word *p, Word value) {
  if (*p < value)
    *p = value;
}
#endif
#if !defined(CVM_STEP) && !defined(CVM_PROFILE)
const char *cvm_version(void) { return CVM_VERSION; }
#endif

static Word readword(const unsigned char *p) {
  return (Word)p[0] | ((Word)p[1] << 8) | ((Word)p[2] << 16) |
         ((Word)p[3] << 24);
}
/* Called only for scalar accesses outside RAM. No guest address is
   converted to a host pointer. Check the entire access before dispatch. */
static const char *device(const CvmHost *host, Word op, Word addr, Word width,
                          Word *value) {
  Word i, mask = width == 1 ? 255u : width == 2 ? 65535u : (Word)-1;
  if (!host || !host->region_count)
    return "invalid memory access";
  for (i = 0; i < host->region_count; ++i) {
    const CvmRegion *r = &host->regions[i];
    if (addr < r->first)
      break;
    if (addr > r->last)
      continue;
    if ((addr & (width - 1)) || width - 1 > r->last - addr)
      return "invalid MMIO access";
    if (op == LOAD) {
      Word result = 0;
      if (!r->read || r->read(host->context, addr, width, &result))
        return "MMIO read denied";
      *value = result & mask;
    } else if (!r->write || r->write(host->context, addr, width, *value & mask))
      return "MMIO write denied";
    return NULL;
  }
  return "invalid memory access";
}

#define trap(s) return (s)
#define CHECK(i)                                                               \
  if ((i) >= count)                                                            \
  return "invalid register"
#define R(i) regs[base + (i)]
#define RANGE(x, n)                                                            \
  if (!(x) || (x) > vm->memory_size || (n) > vm->memory_size - (x))            \
  return "invalid memory access"
/* The step build splits initialization, fetch and dispatch into separate
   calls. The normal and profile builds keep their local interpreter loop. */
#ifdef CVM_STEP
static const char *initialize(CvmState *state, Cvm *vm,
                              const unsigned char *image, size_t length,
                              const CvmHost *host)
#elif defined(CVM_PROFILE)
const char *cvm_run_profile(Cvm *vm, const unsigned char *image, size_t length,
                            CvmProfile *profile) {
  return cvm_run_profile_host(vm, image, length, profile, NULL);
}
const char *cvm_run_profile_host(Cvm *vm, const unsigned char *image,
                                 size_t length, CvmProfile *profile,
                                 const CvmHost *host)
#else
const char *cvm_run(Cvm *vm, const unsigned char *image, size_t length) {
  return cvm_run_host(vm, image, length, NULL);
}
const char *cvm_run_host(Cvm *vm, const unsigned char *image, size_t length,
                         const CvmHost *host)
#endif
{
  Word pc, data, size, sp, i;
  unsigned char *mem = vm->memory;
  const unsigned char *code, *table;
  Word wide = 0, stride;
  int compact;
#ifndef CVM_STEP
  Word base = 0, count = 0, depth = 0, nargs = 0;
  Word op, a, b, c, value;
  Word *regs = vm->regs;
  const unsigned char *p;
  Frame *f;
  int entering = 1;
#endif
  if (length < 16 || image[0] != 'C' || image[1] != 'V' || image[2] != 'M' ||
      (image[3] != '1' && image[3] != '2'))
    return "bad magic";
  compact = image[3] == '2';
  stride = compact ? 4 : 16;
  pc = readword(image + 4);
  sp = data = readword(image + 8);
  size = readword(image + 12);
  if (data < 16 || data > vm->memory_size || data > length - 16 ||
      size > MAX_CODE)
    return "invalid image size";
  if (compact) {
    wide = readword(image + length - 4);
    if (wide > size)
      return "invalid image size";
  }
  if (length - 16 - data != size * stride + wide * 12 + (compact ? 4u : 0u))
    return "invalid image size";
  if (host) {
    Word end = vm->memory_size - 1;
    if ((host->native_count && !host->natives) ||
        (host->region_count && !host->regions))
      return "invalid host table";
    for (i = 0; i < host->region_count; ++i) {
      const CvmRegion *r = &host->regions[i];
      if (r->first <= end || r->first > r->last)
        return "invalid MMIO region";
      end = r->last;
    }
  }
  code = image + 16 + data;
  table = code + size * stride;
#ifndef CVM_STEP
  for (i = 0; i < data; i++)
    mem[i] = image[16 + i];
#endif
#ifdef CVM_STEP
  (void)mem;
  state->pc = pc;
  state->sp = sp;
  state->size = size;
  state->stride = stride;
  state->wide = wide;
  state->code = code;
  state->table = table;
  return NULL;
}

CvmStatus cvm_start(CvmState *state, Cvm *vm, const unsigned char *image,
                    size_t length) {
  return cvm_start_host(state, vm, image, length, NULL);
}
CvmStatus cvm_start_host(CvmState *state, Cvm *vm, const unsigned char *image,
                         size_t length, const CvmHost *host) {
  CvmState empty = {0};
  *state = empty;
  state->vm = vm;
  state->entering = 1;
  state->host = host;
  state->error = initialize(state, vm, image, length, host);
  state->status = state->error ? CVM_TRAPPED : CVM_READY;
  if (!state->error) {
    Word i;
    for (i = 0; i < state->sp; ++i)
      vm->memory[i] = image[16 + i];
  }
  return state->status;
}

const char *cvm_start_cell(CvmState *state, Cvm *vm, const unsigned char *image,
                           size_t length, const CvmHost *host, Word prefix) {
  CvmState next = {0};
  Word i;
  const char *error;
  next.vm = vm;
  next.host = host;
  next.entering = 1;
  next.status = CVM_READY;
  error = initialize(&next, vm, image, length, host);
  if (error)
    return error;
  if (prefix > next.sp || (prefix && prefix < 16))
    return "invalid persistent prefix";
  error = cvm_verify(&next);
  if (error)
    return error;
  for (i = prefix; i < next.sp; ++i)
    vm->memory[i] = image[16 + i];
  vm->result = 0;
  *state = next;
  return NULL;
}

const char *cvm_decode(const CvmState *state, Word pc, CvmInstruction *out) {
  const unsigned char *p, *code = state->code, *table = state->table;
  Word size = state->size, wide = state->wide, stride = state->stride;
  Word op, a, b, c;
  int compact = stride == 4;
#else
  for (;;) {
#endif
    if (pc >= size)
      trap("invalid instruction address");
    p = code + stride * pc++;
    op = p[0];
    if (compact && !(op & WIDE)) {
      a = p[1];
      b = p[2];
      c = p[3];
    } else {
      if (compact) {
        Word index = readword(p) >> 8;
        if (index >= wide)
          trap("invalid wide operand");
        op &= ~WIDE;
        p = table + 12 * index;
      } else {
        op = readword(p);
        if (op > PUTS)
          trap("unknown opcode");
        p += 4;
      }
      a = readword(p);
      b = readword(p + 4);
      c = readword(p + 8);
    }
#ifdef CVM_STEP
  out->op = op;
  out->a = a;
  out->b = b;
  out->c = c;
  return NULL;
}

static const char *execute(CvmState *state) {
  Cvm *vm = state->vm;
  const CvmHost *host = state->host;
  Word *regs = vm->regs;
  unsigned char *mem = vm->memory;
  Word pc = state->pc, sp = state->sp, base = state->base;
  Word depth = state->depth, count = state->count, nargs = state->nargs;
  int entering = state->entering;
  Frame *f;
  Word op, a, b, c, i, value;
  CvmInstruction ins;
  const char *error = cvm_decode(state, pc, &ins);
  if (error) return error;
  pc++;
  op = ins.op;
  a = ins.a;
  b = ins.b;
  c = ins.c;
  do {
#endif
#ifdef CVM_PROFILE
    increment(&profile->instructions);
    if (op <= LAST_OPCODE)
      increment(&profile->opcodes[op]);
    if (profile->pc_counts && pc - 1 < profile->pc_capacity)
      increment(&profile->pc_counts[pc - 1]);
#endif
    if (entering != (op == ENTER))
      trap("invalid function entry");
    if ((op >= ADD && op <= SLE) || (op >= ADDI && op <= SLEI)) {
      const char *err;
      CHECK(a);
      CHECK(b);
      if (op >= ADDI)
        op -= ADDI - ADD;
      else {
        CHECK(c);
        c = R(c);
      }
      /* Both forms now have a checked left register and a value in c.
         These common unsigned operations wrap and cannot trap. */
      if (op == ADD) {
        R(a) = R(b) + c;
        continue;
      }
      if (op == SUB) {
        R(a) = R(b) - c;
        continue;
      }
      if (op == MUL) {
        R(a) = R(b) * c;
        continue;
      }
      err = arithmetic_error(op, c);
      if (err)
        return err;
      R(a) = calculate(op, R(b), c);
      continue;
    }
    if (op != ENTER && op != JMP) {
      CHECK(a);
    }
    /* B and C can be literals or registers. Validate them in the handler
       that knows their roles, before any access or side effect. */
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
#ifdef CVM_PROFILE
      peak(&profile->registers, base + count);
      peak(&profile->stack_bytes, sp - data);
#endif
      nargs = 0;
      entering = 0;
      break;
    case IMM:
      R(a) = b;
      break;
    case MOV:
      CHECK(b);
      R(a) = R(b);
      break;
    case LOCAL:
      if (b > sp)
        trap("invalid local");
      R(a) = sp - b;
      break;
    case LOAD:
    case STORE: {
      CHECK(b);
      if (c != 1 && c != 2 && c != 4)
        trap("invalid width");
      if (R(b) >= vm->memory_size) {
        const char *err = device(host, op, R(b), c, &R(a));
        if (err)
          return err;
        break;
      }
      RANGE(R(b), c);
      /* Resolve the address before changing a possibly aliased register. */
      {
        unsigned char *q = mem + R(b);
        if (op == LOAD) {
          value = c == 4   ? readword(q)
                  : c == 2 ? (Word)q[0] | ((Word)q[1] << 8)
                           : q[0];
          R(a) = value;
        } else {
          value = R(a);
          q[0] = (unsigned char)value;
          if (c >= 2)
            q[1] = (unsigned char)(value >> 8);
          if (c == 4) {
            q[2] = (unsigned char)(value >> 16);
            q[3] = (unsigned char)(value >> 24);
          }
        }
      }
      break;
    }
    case COPY: {
      unsigned char *dst;
      const unsigned char *src;
      Word length;
      CHECK(b);
      CHECK(c);
      length = R(c);
      RANGE(R(a), length);
      RANGE(R(b), length);
      dst = mem + R(a);
      src = mem + R(b);
      /* Cache the operands so byte stores cannot force register reloads.
         Copy backwards only for a rightward overlap. */
      if (dst == src)
        break;
      if (dst > src && dst < src + length) {
        for (i = length; i > 0; i--)
          dst[i - 1] = src[i - 1];
      } else {
        for (i = 0; i < length; i++)
          dst[i] = src[i];
      }
      break;
    }
    case FILL: {
      unsigned char *dst;
      Word length;
      CHECK(b);
      CHECK(c);
      value = R(b);
      length = R(c);
      RANGE(R(a), length);
      dst = mem + R(a);
      for (i = 0; i < length; i++)
        dst[i] = (unsigned char)value;
      break;
    }
    case JMP:
      pc = a;
      break;
    case BGEI:
      if ((R(a) ^ SIGN) >= (c ^ SIGN))
        pc = b;
      break;
    case BGEUI:
      if (R(a) >= c)
        pc = b;
      break;
    case JZ:
      if (!R(a))
        pc = b;
      break;
    case JNZ:
      if (R(a))
        pc = b;
      break;
    case PUSH:
      if (nargs >= vm->register_count - base - count)
        trap("too many arguments");
      regs[base + count + nargs++] = R(a);
#ifdef CVM_PROFILE
      peak(&profile->registers, base + count + nargs);
#endif
      break;
    case NATIVE: {
      const CvmNative *fn;
      int status;
      if (!host || b >= host->native_count || !host->natives[b].call)
        trap("unbound native function");
      fn = &host->natives[b];
      if (nargs != c || c != fn->arity)
        trap("invalid native argument count");
      value = 0;
      status = fn->call(host->context, regs + base + count, &value);
      if (status == CVM_NATIVE_HALT) {
        vm->result = value;
#ifdef CVM_STEP
        state->status = CVM_HALTED;
#endif
        return NULL;
      }
      if (status)
        trap("native call failed");
      R(a) = value;
      nargs = 0;
      break;
    }
    case CALL1:
    case CALLD:
    case CALL:
      if (op == CALL) {
        CHECK(b);
      }
      if (op == CALL1) {
        CHECK(c);
        if (nargs)
          trap("unused arguments");
        if (count == vm->register_count - base)
          trap("too many arguments");
        regs[base + count] = R(c);
        nargs = 1;
#ifdef CVM_PROFILE
        peak(&profile->registers, base + count + 1);
#endif
      }
      if (depth >= vm->frame_count)
        trap("call stack exhausted");
      f = &vm->frames[depth++];
#ifdef CVM_PROFILE
      peak(&profile->frames, depth);
#endif
      f->pc = pc;
      f->base = base;
      f->count = count;
      f->sp = sp;
      f->dest = a;
      pc = op == CALL ? R(b) : b;
      base += count;
#ifdef CVM_STEP
      /* Only incoming arguments are live until ENTER succeeds. */
      count = nargs;
#endif
      entering = 1;
      break;
    case RET: {
      Word result = R(a);
      if (nargs)
        trap("unused arguments");
      if (!depth) {
        vm->result = result;
#ifdef CVM_STEP
        state->status = CVM_HALTED;
#endif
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
      CHECK(b);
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
      CHECK(b);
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
#ifdef CVM_STEP
  while (0);
  /* Commit only successful instructions. Traps and the outer RET leave
     their original instruction and register window selected. */
  state->pc = pc;
  state->sp = sp;
  state->base = base;
  state->count = count;
  state->depth = depth;
  state->nargs = nargs;
  state->entering = entering;
  return NULL;
}

CvmStatus cvm_step(CvmState *state) {
  if (state->status == CVM_READY) {
    state->error = execute(state);
    if (state->error) state->status = CVM_TRAPPED;
  }
  return state->status;
#endif
}

#ifdef CVM_STEP
CvmStatus cvm_slice(CvmState *state, Word budget, Word *executed) {
  Word used = 0;
  while (used < budget && state->status == CVM_READY) {
    cvm_step(state);
    ++used;
  }
  if (executed)
    *executed = used;
  return state->status;
}

/* Optional preflight, independent of the fast interpreter loop. */
const char *cvm_verify(const CvmState *s) {
  Word service;
  return cvm_verify_service(s, &service);
}

const char *cvm_verify_service(const CvmState *s, Word *service) {
  CvmInstruction ins;
  Word pc;
  const CvmHost *host = s->host;
  if (s->status == CVM_TRAPPED)
    return s->error;
  if (cvm_decode(s, s->pc, &ins) || ins.op != ENTER || ins.b)
    return "invalid program entry";
  for (pc = 0; pc < s->size; ++pc) {
    const char *error = cvm_decode(s, pc, &ins);
    if (error)
      return error;
    if (ins.op > LAST_OPCODE)
      return "unknown opcode";
    if ((ins.op == JMP && ins.a >= s->size) ||
        ((ins.op == JNZ || (ins.op >= JZ && ins.op <= CALL1)) &&
         ins.b >= s->size))
      return "invalid branch target";
    if (ins.op == ENTER && (!ins.a || ins.b > ins.a ||
        ins.a > s->vm->register_count || ins.c > s->vm->memory_size - s->sp))
      return "invalid or oversized function frame";
    if ((ins.op == LOAD || ins.op == STORE) &&
        ins.c != 1 && ins.c != 2 && ins.c != 4)
      return "invalid width";
    if (ins.op == NATIVE) {
      if (!host || ins.b >= host->native_count || !host->natives[ins.b].call) {
        *service = ins.b;
        return "unbound native function";
      }
      if (host->natives[ins.b].arity != ins.c)
        return "invalid native argument count";
    }
  }
  return NULL;
}
#endif
