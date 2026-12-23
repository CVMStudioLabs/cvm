#include "values.h"
#include "../fp_bits.h"
#include "source.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct Variable Variable;
struct Variable {
  char name[512], storage;
  Word unit, id, offset, first, end, arg;
  DType *type;
  Variable *next;
};
static Variable *variables;
static DType *types;
static void *create(size_t n) {
  void *p = calloc(1, n);
  if (!p) {
    fputs("out of memory\n", stderr);
    exit(125);
  }
  return p;
}
static DType *type_id(Word u, Word id) {
  DType *t;
  if (!id)
    return NULL;
  for (t = types; t; t = t->next)
    if (t->unit == u && t->id == id)
      return t;
  t = create(sizeof *t);
  t->unit = u;
  t->id = id;
  t->next = types;
  types = t;
  return t;
}
void values_free(void) {
  while (variables) {
    Variable *v = variables;
    variables = v->next;
    free(v);
  }
  while (types) {
    DType *t = types;
    types = t->next;
    while (t->fields) {
      Member *m = t->fields;
      t->fields = m->next;
      free(m);
    }
    free(t);
  }
}
int value_record(Word pc, Word u, char k, char *text) {
  unsigned long a, b, c, d;
  char kind, name[512];
  DType *t;
  Variable *v;
  if (k == 'T' &&
      sscanf(text, "%lu %c %lu %lu %lu", &a, &kind, &b, &c, &d) == 5) {
    t = type_id(u, (Word)a);
    if (!t || t->kind)
      return 0;
    t->kind = kind;
    t->size = (Word)b;
    t->uns = (Word)c;
    t->base = type_id(u, (Word)d);
    return 1;
  }
  if (k == 'M' && sscanf(text, "%lu %lu %lu %511s", &a, &b, &c, name) == 4) {
    Member *m;
    t = type_id(u, (Word)a);
    if (!t || !(Word)b)
      return 0;
    m = create(sizeof *m);
    strcpy(m->name, name);
    m->offset = (Word)c;
    m->type = type_id(u, (Word)b);
    m->next = t->fields;
    t->fields = m;
    return 1;
  }
  if (k == 'V' &&
      sscanf(text, "%lu %c %lu %lu %511s", &a, &kind, &b, &c, name) == 5 &&
      (Word)b) {
    v = create(sizeof *v);
    v->unit = u;
    v->offset = (Word)a;
    v->storage = kind;
    v->type = type_id(u, (Word)b);
    v->id = (Word)c;
    strcpy(v->name, name);
    v->first = pc;
    v->end = (Word)-1;
    v->next = variables;
    variables = v;
    return 1;
  }
  if ((k == 'A' || k == 'E') &&
      sscanf(text, "%lu %lu", &a, &b) == (k == 'A' ? 2 : 1)) {
    for (v = variables; v; v = v->next)
      if (v->unit == u && v->id == a) {
        if (k == 'E')
          v->end = pc;
        else
          v->arg = (Word)b;
        return 1;
      }
  }
  return 0;
}
int value_read(View *v, DValue *x) {
  Word n, i;
  Cvm *vm = v->state->vm;
  if (!x->type || !x->address)
    return 0;
  n = x->type->size;
  if (!n || x->address >= vm->memory_size || n > vm->memory_size - x->address)
    return 0;
  x->value = 0;
  if (x->type->kind == 's' || x->type->kind == 'a')
    return 1;
  if (x->type->kind == 'd' && n == 8)
    return 1;
  if (n > 4)
    return 0;
  for (i = 0; i < n; ++i)
    x->value |= (Word)vm->memory[x->address + i] << (8 * i);
  if (n < 4 && !x->type->uns && (x->value & ((Word)1 << (8 * n - 1))))
    x->value |= (Word)-1 << (8 * n);
  return 1;
}
static int visible(View *v, Variable *s) {
  if (s->storage == 'g')
    return 1;
  if (!locations || v->pc >= v->state->size || locations[v->pc].unit != s->unit)
    return 0;
  if (s->storage == 's')
    return 1;
  if (s->storage == 'p' && s->first < v->state->size &&
      locations[s->first].entry == locations[v->pc].entry)
    return 1;
  return s->first <= v->pc && v->pc < s->end;
}
static int resolve(View *v, Variable *s, DValue *x) {
  CvmState *st = v->state;
  x->type = s->type;
  if (s->storage == 'p' && !v->frame &&
      locations[v->pc].line == locations[locations[v->pc].entry].line &&
      s->arg < st->count && v->pc <= s->first + 1) {
    x->address = 0;
    x->value = st->vm->regs[st->base + s->arg];
    if (x->type->kind == 's' || (x->type->kind == 'd' && x->type->size == 8)) {
      x->address = x->value;
      return value_read(v, x);
    }
    return 1;
  }
  if (s->storage == 'l' || s->storage == 'p') {
    if (s->offset > v->sp || (!v->frame && st->entering))
      return 0;
    x->address = v->sp - s->offset;
  } else
    x->address = s->offset;
  return value_read(v, x);
}
static Variable *lookup(View *v, const char *name) {
  Variable *s, *global = NULL;
  for (s = variables; s; s = s->next)
    if (!strcmp(name, s->name) && visible(v, s)) {
      if (s->storage == 'g') {
        if (!global)
          global = s;
      } else if (s->storage == 's')
        global = s;
      else
        return s;
    }
  return global;
}
int value_lookup(View *v, const char *name, DValue *out) {
  Variable *s = lookup(v, name);
  return s && resolve(v, s, out);
}
static void print_type(DType *t, int depth) {
  if (!t || depth > 12) {
    fputs("?", stderr);
    return;
  }
  if (t->kind == 'p' || t->kind == 'a') {
    print_type(t->base, depth + 1);
    if (t->kind == 'p')
      fputs(" *", stderr);
    else
      fprintf(stderr, "[%lu]",
              (unsigned long)(t->base && t->base->size ? t->size / t->base->size
                                                       : 0));
  } else if (t->kind == 't')
    fputs("STRING", stderr);
  else if (t->kind == 'q')
    fputs("FIXED", stderr);
  else if (t->kind == 'r')
    fputs("DOUBLE", stderr);
  else if (t->kind == 's')
    fputs("record", stderr);
  else if (t->kind == 'd')
    fputs(t->size == 4 ? "float" : "double", stderr);
  else if (t->kind == 'v')
    fputs("void", stderr);
  else if (t->kind == 'f')
    fputs("function", stderr);
  else
    fprintf(stderr, "%s%s", t->uns ? "unsigned " : "",
            t->size == 1   ? "char"
            : t->size == 2 ? "short"
                           : "int");
}
void value_type(DType *t) {
  Member *m;
  print_type(t, 0);
  if (t && t->kind == 's') {
    fputs(" { ", stderr);
    for (m = t->fields; m; m = m->next) {
      print_type(m->type, 0);
      fprintf(stderr, " %s; ", m->name);
    }
    fputc('}', stderr);
  }
}
static void real_text(View *v, DValue x, char *text) {
  float single;
  double number;
  if (!fp_supported()) {
    strcpy(text, "<unsupported>");
    return;
  }
  if (x.type->size == 4) {
    memcpy(&single, &x.value, 4);
    sprintf(text, "%.9g", (double)single);
  } else if (x.type->size == 8 && value_read(v, &x)) {
    fp_bytes(&number, v->state->vm->memory + x.address, 8);
    sprintf(text, "%.17g", number);
  } else
    strcpy(text, "<unavailable>");
}

int value_set_real(View *v, DValue *x, const char *text) {
  char *end;
  double d;
  float f;
  if (!fp_supported() || !value_read(v, x))
    return 0;
  d = strtod(text, &end);
  if (end == text || d > DBL_MAX || d < -DBL_MAX || d != d)
    return 0;
  while (isspace((unsigned char)*end))
    end++;
  if (*end)
    return 0;
  if (x->type->size == 4 && d <= FLT_MAX && d >= -FLT_MAX) {
    f = (float)d;
    fp_bytes(v->state->vm->memory + x->address, &f, 4);
  } else if (x->type->size == 8)
    fp_bytes(v->state->vm->memory + x->address, &d, 8);
  else
    return 0;
  return value_read(v, x);
}

/** Resolve BASIC scalar values without following addresses outside guest RAM.
 */
int value_number(View *v, DValue x, double *out) {
  DType real = {'d', 8, 0, 0, 0, NULL, NULL, NULL};
  if (x.type->kind == 'R') {
    *out = x.number;
    return 1;
  }
  if (x.type->kind == 'r') {
    x.type = &real;
    x.address = x.value;
    if (!fp_supported() || !value_read(v, &x))
      return 0;
    fp_bytes(out, v->state->vm->memory + x.address, 8);
    return 1;
  }
  if (x.type->kind != 'q' && x.type->kind != 'i')
    return 0;
  *out = !x.type->uns && (x.value >> 31) ? -(double)(0u - x.value)
                                         : (double)x.value;
  if (x.type->kind == 'q')
    *out /= 65536.0;
  return 1;
}
static void basic_text(View *v, DValue x, char *out) {
  Word addr = x.value, size = v->state->vm->memory_size;
  int n = 0;
  if (x.type->kind == 'q') {
    double number = addr >> 31 ? -(double)(0u - addr) : (double)addr;
    sprintf(out, "%.10g", number / 65536.0);
  } else if (x.type->kind == 'r') {
    DType real = {'d', 8, 0, 0, 0, NULL, NULL, NULL};
    x.type = &real;
    x.address = addr;
    real_text(v, x, out);
  } else if (!addr || addr >= size)
    strcpy(out, "<unavailable>");
  else {
    out[n++] = '"';
    while (n < 58 && addr < size) {
      int ch = v->state->vm->memory[addr++];
      if (!ch)
        break;
      out[n++] = (char)(isprint(ch) ? ch : '?');
    }
    if (n == 58 && addr < size && v->state->vm->memory[addr]) {
      memcpy(out + n, "...", 3);
      n += 3;
    }
    out[n++] = '"';
    out[n] = 0;
  }
}

static void show(View *v, DValue x, int depth, int *budget) {
  DType *t = x.type;
  if (--*budget < 0 || depth > 5) {
    fputs("...", stderr);
    return;
  }
  if (t->kind == 's' || t->kind == 'a') {
    Member *m = t->fields;
    Word off = 0;
    fputc('{', stderr);
    while (*budget > 0 && (t->kind == 's' ? m != NULL : off < t->size)) {
      DValue child;
      if (t->kind == 's') {
        fprintf(stderr, "%s = ", m->name);
        off = m->offset;
        child.type = m->type;
        m = m->next;
      } else
        child.type = t->base;
      if (!child.type || !child.type->size || off > t->size ||
          child.type->size > t->size - off)
        break;
      child.address = x.address + off;
      if (!value_read(v, &child))
        break;
      show(v, child, depth + 1, budget);
      off += child.type->size;
      if (t->kind == 's' ? m != NULL : off < t->size)
        fputs(*budget > 0 ? ", " : ", ...", stderr);
    }
    fputc('}', stderr);
  } else if (t->kind == 'R')
    fprintf(stderr, "%.12g", x.number);
  else if (strchr("tqr", t->kind)) {
    char text[64];
    basic_text(v, x, text);
    fputs(text, stderr);
  } else if (t->kind == 'd') {
    char text[64];
    real_text(v, x, text);
    fputs(text, stderr);
  } else if (t->kind == 'p')
    fprintf(stderr, "0x%08lx", (unsigned long)x.value);
  else if (!t->uns && (x.value >> 31))
    fprintf(stderr, "-%lu", (unsigned long)(0u - x.value));
  else
    fprintf(stderr, "%lu", (unsigned long)x.value);
}
void value_show(View *v, DValue x) {
  int budget = 64;
  show(v, x, 0, &budget);
}
void values_list(View *v, char group) {
  Variable *s;
  for (s = variables; s; s = s->next) {
    DValue x;
    char k = s->storage == 's' ? 'g' : s->storage == 'b' ? 'l' : s->storage;
    if (k != group || !visible(v, s) ||
        (group != 'g' && lookup(v, s->name) != s))
      continue;
    fprintf(stderr, "%s = ", s->name);
    if (resolve(v, s, &x))
      value_show(v, x);
    else
      fputs("<unavailable>", stderr);
    fputc('\n', stderr);
  }
}

/** Emit bounded, single-line previews without recursively walking aggregates.
 */
void values_preview(View *v, void (*row)(void *, const char *), void *context) {
  Variable *s;
  for (s = variables; s; s = s->next) {
    DValue x;
    char line[600], text[64];
    if (!strchr("plb", s->storage) || !visible(v, s) || lookup(v, s->name) != s)
      continue;
    if (s->storage == 'l' && v->pc == s->first)
      strcpy(text, "<at declaration>");
    else if (!resolve(v, s, &x))
      strcpy(text, "<unavailable>");
    else if (x.type->kind == 'a' && x.type->base && x.type->base->size) {
      DType *t = x.type;
      int i = 0;
      strcpy(text, "array");
      while (i++ < 4 && t->kind == 'a' && t->base && t->base->size) {
        sprintf(text + strlen(text), "[%lu]",
                (unsigned long)(t->size / t->base->size));
        t = t->base;
      }
    } else if (strchr("sa", x.type->kind))
      sprintf(text, "@0x%08lx", (unsigned long)x.address);
    else if (strchr("tqr", x.type->kind))
      basic_text(v, x, text);
    else if (x.type->kind == 'd')
      real_text(v, x, text);
    else if (x.type->kind == 'p')
      sprintf(text, "0x%08lx", (unsigned long)x.value);
    else if (!x.type->uns && x.value >> 31)
      sprintf(text, "-%lu", (unsigned long)(0u - x.value));
    else
      sprintf(text, "%lu", (unsigned long)x.value);
    sprintf(line, "%s = %s", s->name, text);
    row(context, line);
  }
}

/** Find the lexical end of an automatic object containing this address. */
Word local_end(View *v, Word address) {
  Variable *s;
  for (s = variables; s; s = s->next) {
    DValue x;
    if ((s->storage == 'l' || s->storage == 'p') && visible(v, s) &&
        resolve(v, s, &x) && x.address && address >= x.address &&
        address - x.address < x.type->size)
      return s->end;
  }
  return 0;
}
