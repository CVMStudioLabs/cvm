#include "cvm_ir.h"
#include "alu.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Information about one virtual register. A value copied from another
   register is valid only while that source retains the same version. */
typedef struct {
  int block, version, copied_version, known, copy;
  Word value, source;
  int uses, region, pinned, assigned;
  Word slot;
  Record *last;
} Reg;

static void *array(size_t n, size_t size) {
  void *p = calloc(n ? n : 1, size);
  if (!p) {
    fputs("cvmgen: optimizer out of memory\n", stderr);
    exit(1);
  }
  return p;
}

/* List read operands only. The destination, if present, is always A.
   Relocations and branch indices must never be renumbered. */
static int inputs(Record *r, Word **v) {
  if (r->op >= ADDI && r->op <= SLEI) {
    v[0] = &r->b;
    return 1;
  }
  switch (r->op) {
  case CALL1:
    v[0] = &r->c;
    return 1;
  case NATIVE:
  case CALLD:
  case IMM:
  case LOCAL:
  case IN:
  case JMP:
    return 0;
  case PUSH:
  case RET:
  case JZ:
  case BGEI:
  case BGEUI:
  case JNZ:
    v[0] = &r->a;
    return 1;
  case MOV:
  case LOAD:
  case OUT:
  case PUTS:
  case CALL:
    v[0] = &r->b;
    return 1;
  case STORE:
    v[0] = &r->a;
    v[1] = &r->b;
    return 2;
  case COPY:
  case FILL:
    v[0] = &r->a;
    v[1] = &r->b;
    v[2] = &r->c;
    return 3;
  default:
    v[0] = &r->b;
    v[1] = &r->c;
    return 2;
  }
}
static int writes(int op) {
  return op == NATIVE || op == IMM || op == MOV || op == LOCAL || op == LOAD ||
         (op >= ADD && op <= SLE) || op == CALL || op == IN || op == OUT ||
         op == PUTS || op == CALLD || op == CALL1 || (op >= ADDI && op <= SLEI);
}
static int terminates(int op) {
  return op == JMP || op == JNZ || op == JZ || op == BGEI || op == BGEUI ||
         op == RET;
}
static int literal(Record *r) { return r->op == IMM && !strcmp(r->label, "-"); }
static int removable(Record *r) {
  /* Preserve reads, I/O, relocations and arithmetic that could trap. */
  return (r->op >= ADDI && r->op <= SLEI) || literal(r) || r->op == LOCAL ||
         r->op == MOV || (r->op >= ADD && r->op <= MUL) ||
         (r->op >= AND && r->op <= XOR) || (r->op >= EQ && r->op <= SLE);
}
static int known(Reg *r, int block) { return r->block == block && r->known; }
static void fold(Record *r, Reg *regs, int block, int compact) {
  Reg *x = &regs[r->b], *y = &regs[r->c];
  if (known(x, block) && known(y, block) &&
      !arithmetic_error(r->op, y->value)) {
    r->b = calculate(r->op, x->value, y->value);
    r->c = 0;
    r->op = IMM;
  } else if (known(y, block) &&
             ((!y->value &&
               (r->op == ADD || r->op == SUB || r->op == OR || r->op == XOR ||
                r->op == SHL || r->op == SHR || r->op == SAR)) ||
              (y->value == 1 && r->op == MUL))) {
    r->op = MOV;
    r->c = 0;
  } else if (compact && known(y, block) && !arithmetic_error(r->op, y->value)) {
    r->op += ADDI - ADD;
    r->c = y->value;
  } else if (compact && known(x, block) &&
             (r->op == ADD || r->op == MUL || r->op == AND || r->op == OR ||
              r->op == XOR || r->op == EQ || r->op == NE)) {
    r->op += ADDI - ADD;
    r->b = r->c;
    r->c = x->value;
  }
}
static void simplify(Record *entry, Reg *regs, int compact) {
  Record *r, *next;
  int block = 1, dead = 0, i, n;
  Word *v[3];
  for (r = entry->next; r; r = r->next) {
    Reg *d;
    if (r->op == RESIDENT) {
      regs[r->a].pinned = 1;
      r->op = OMIT;
      continue;
    }
    if (r->op == LABEL) {
      block++;
      dead = 0;
      continue;
    }
    /* Lexical scope boundaries survive even when a return ends a block. */
    if (r->op == DEBUG_RECORD)
      continue;
    if (dead) {
      r->op = OMIT;
      continue;
    }
    if (r->op == JMP) {
      for (next = r->next; next && next->op == LABEL; next = next->next)
        if (!strcmp(next->label, r->label)) {
          r->op = OMIT;
          break;
        }
      if (r->op == OMIT)
        continue;
    }
    n = inputs(r, v);
    for (i = 0; i < n; i++) {
      Reg *x = &regs[*v[i]];
      if (x->block == block && x->copy &&
          regs[x->source].version == x->copied_version)
        *v[i] = x->source;
    }
    if (r->op >= ADD && r->op <= SLE)
      fold(r, regs, block, compact);
    if (r->op == MOV && r->a == r->b) {
      r->op = OMIT;
      continue;
    }
    if (writes(r->op)) {
      d = &regs[r->a];
      d->version++;
      d->block = block;
      d->copy = 0;
      d->known = literal(r);
      if (d->known)
        d->value = r->b;
      if (r->op == MOV) {
        Reg *src = &regs[r->b];
        d->copy = 1;
        d->source = r->b;
        d->copied_version = src->version;
        d->known = known(src, block);
        d->value = src->value;
      }
    }
    if (terminates(r->op)) {
      block++;
      dead = r->op == JMP || r->op == RET;
    }
  }
}

/* Reverse traversal removes chains of unused, side-effect-free operations.
   Count reads globally so values used by another block are retained. */
static void prune(Record *entry, Reg *regs) {
  Record *r, **list;
  Word *v[3];
  size_t len = 0;
  int i, n;
  for (r = entry->next; r; r = r->next)
    if (r->op >= 0)
      len++;
  list = array(len, sizeof *list);
  len = 0;
  for (r = entry->next; r; r = r->next)
    if (r->op >= 0) {
      list[len++] = r;
      n = inputs(r, v);
      for (i = 0; i < n; i++)
        regs[*v[i]].uses++;
    }
  while (len) {
    r = list[--len];
    if (removable(r) && !regs[r->a].uses) {
      n = inputs(r, v);
      for (i = 0; i < n; i++)
        regs[*v[i]].uses--;
      r->op = OMIT;
    }
  }
  free(list);
}
/* Fuse only adjacent instructions with a single-use, single-definition
   temporary. A label breaks adjacency even when it emits no code. */
static void combine(Record *entry, Reg *regs) {
  Record *r, *prev = NULL;
  for (r = entry->next; r; r = r->next) {
    if (r->op == OMIT)
      continue;
    if (prev && writes(prev->op) && prev->a >= entry->b &&
        !regs[prev->a].pinned && regs[prev->a].version == 1 &&
        regs[prev->a].uses == 1) {
      if (r->op == MOV && prev->a == r->b) {
        prev->a = r->a;
        r->op = OMIT;
        continue;
      }
      if (r->op == JZ && prev->a == r->a &&
          (prev->op == SLTI || prev->op == ULTI)) {
        r->op = prev->op == SLTI ? BGEI : BGEUI;
        r->a = prev->b;
        r->c = prev->c;
        prev->op = OMIT;
      }
    }
    prev = r;
  }
}
static int operands(Record *r, Word **v) {
  int n = inputs(r, v);
  if (writes(r->op))
    v[n++] = &r->a;
  return n;
}

/* Keep incoming arguments fixed. Values spanning basic blocks and mutable
   locals get dedicated slots, so backward jumps cannot clobber them.
   Recycle other slots after their last use within the block. */
static void allocate_slots(Record *entry, Reg *regs, int count) {
  int i, n, region = 1, available = 0;
  Record *r;
  Word *v[4], *pool = array(count, sizeof *pool), high = entry->b;
  for (r = entry->next; r; r = r->next) {
    if (r->op == LABEL) {
      region++;
      continue;
    }
    if (r->op < 0)
      continue;
    n = operands(r, v);
    for (i = 0; i < n; i++) {
      Reg *x = &regs[*v[i]];
      if (x->region && x->region != region)
        x->pinned = 1;
      x->region = region;
      x->last = r;
    }
    if (terminates(r->op))
      region++;
  }
  for (i = 0; i < count; i++) {
    if ((Word)i < entry->b) {
      regs[i].slot = (Word)i;
      regs[i].assigned = regs[i].pinned = 1;
    } else if (regs[i].pinned && regs[i].last) {
      regs[i].slot = high++;
      regs[i].assigned = 1;
    }
  }
  for (r = entry->next; r; r = r->next)
    if (r->op >= 0) {
      int dest = writes(r->op);
      n = inputs(r, v);
      /* The interpreter reads all sources before writing A. Reuse a
         dying source slot for the result, including aliased loads. */
      for (i = 0; i < n; i++) {
        Reg *x = &regs[*v[i]];
        if (!x->pinned && x->last == r && (!dest || *v[i] != r->a)) {
          pool[available++] = x->slot;
          x->last = NULL;
        }
        *v[i] = x->slot;
      }
      if (dest) {
        Reg *d = &regs[r->a];
        if (!d->assigned) {
          d->slot = available ? pool[--available] : high++;
          d->assigned = 1;
        }
        r->a = d->slot;
        if (!d->pinned && d->last == r)
          pool[available++] = d->slot;
        if (r->op == MOV && r->a == r->b)
          r->op = OMIT;
      }
    }
  entry->a = high ? high : 1;
  free(pool);
}
void cvm_ir_optimize(Record *entry, int count, int compact) {
  Reg *regs = array(count, sizeof *regs);
  simplify(entry, regs, compact);
  prune(entry, regs);
  combine(entry, regs);
  allocate_slots(entry, regs, count);
  free(regs);
}
