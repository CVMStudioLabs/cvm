#include "expr.h"
#include "../alu.h"
#include "../promote.h"
#include "source.h"
#include <ctype.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>

/* Side-effect-free precedence parser. Addresses always refer to guest RAM. */
typedef struct {
  const char *p;
  View *v;
  int used, skip, basic, assign;
} Parser;
static DType temp[128];
static DType integer = {'i', 4, 0, 0, 0, NULL, NULL, NULL};
static DType computed = {'R', 8, 0, 0, 0, NULL, NULL, NULL};
static DType positive = {'i', 4, 1, 0, 0, NULL, NULL, NULL};
static int parse(Parser *p, int min, DValue *x);
static void spaces(Parser *p) {
  while (isspace((unsigned char)*p->p))
    ++p->p;
}
static int take(Parser *p, const char *word) {
  size_t n = strlen(word);
  spaces(p);
  if (strncmp(p->p, word, n))
    return 0;
  p->p += n;
  return 1;
}
static int ident(Parser *p, char *name) {
  size_t i = 0;
  spaces(p);
  if (!isalpha((unsigned char)*p->p) && *p->p != '_')
    return 0;
  while (isalnum((unsigned char)*p->p) || *p->p == '_') {
    if (i >= 255)
      return 0;
    name[i++] = p->basic ? (char)tolower((unsigned char)*p->p) : *p->p;
    ++p->p;
  }
  if (p->basic && *p->p == '$')
    ++p->p;
  name[i] = 0;
  return 1;
}
static DType *pointer(Parser *p, DType *t) {
  DType *r;
  if (p->used >= 128)
    return NULL;
  r = &temp[p->used++];
  *r = positive;
  r->kind = 'p';
  r->base = t;
  return r;
}
static int scalar(DValue *x) {
  return x->type && (x->type->kind == 'i' || x->type->kind == 'p');
}
static int load(Parser *p, DValue *x, Word address, DType *type) {
  x->type = type;
  x->address = address;
  if (!type)
    return 0;
  if (p->skip) {
    x->value = 0;
    return 1;
  }
  return value_read(p->v, x);
}
/** Match a whole BASIC operator with case-insensitive spelling. */
static int basic_word(const char *s, const char *word) {
  while (*word)
    if (tolower((unsigned char)*s++) != *word++)
      return 0;
  return !isalnum((unsigned char)*s) && *s != '_';
}
static int atom(Parser *p, DValue *x) {
  char name[256], op;
  DType *t;
  spaces(p);
  op = *p->p;
  x->address = 0;
  x->type = &integer;
  if (p->basic && basic_word(p->p, "not")) {
    p->p += 3;
    if (!parse(p, 6, x) || !scalar(x))
      return 0;
    x->address = 0;
    x->value = !x->value;
    x->type = &integer;
    return 1;
  }
  if (take(p, "(")) {
    const char *save = p->p;
    int uns = take(p, "unsigned");
    if ((take(p, "int") || uns) && take(p, "*") && take(p, ")")) {
      if (!atom(p, x) || !scalar(x))
        return 0;
      x->address = 0;
      x->type = pointer(p, uns ? &positive : &integer);
      return x->type != NULL;
    }
    p->p = save;
    if (!parse(p, 1, x) || !take(p, ")"))
      return 0;
  } else if (op && strchr("+-!~*&", op)) {
    ++p->p;
    if (*p->p == op && (op == '+' || op == '-'))
      return 0;
    if (!atom(p, x))
      return 0;
    if (op == '&') {
      if (!x->address && !p->skip)
        return 0;
      x->type = pointer(p, x->type);
      x->value = x->address;
      x->address = 0;
      return x->type != NULL;
    }
    if (p->basic && (op == '-' || op == '+') && !scalar(x)) {
      if (!value_number(p->v, *x, &x->number))
        return 0;
      if (op == '-')
        x->number = -x->number;
      x->type = &computed;
      x->address = x->value = 0;
      return 1;
    }
    if (!scalar(x))
      return 0;
    if (op == '*')
      return x->type->kind == 'p' && load(p, x, x->value, x->type->base);
    if (op != '!') {
      if (x->type->kind != 'i')
        return 0;
      x->type =
          word_unsigned(x->type->uns, x->type->size) ? &positive : &integer;
    }
    if (op == '!') {
      x->value = !x->value;
      x->type = &integer;
    } else if (op == '-')
      x->value = 0u - x->value;
    else if (op == '~')
      x->value = ~x->value;
    x->address = 0;
    return 1;
  } else if (isdigit((unsigned char)op)) {
    char *end;
    unsigned long n;
    errno = 0;
    n = strtoul(p->p, &end, p->basic ? 10 : 0);
    if (p->basic &&
        (*end == '.' || *end == 'e' || *end == 'E' || *end == '!')) {
      x->number = strtod(p->p, &end);
      p->p = end + (*end == '!');
      x->type = &computed;
      x->value = 0;
      return !errno;
    }
    if (errno || n > 4294967295UL)
      return 0;
    p->p = end;
    x->value = (Word)n;
    if (take(p, "u") || take(p, "U") || n > 2147483647UL)
      x->type = &positive;
  } else if (!ident(p, name) || !value_lookup(p->v, name, x))
    return 0;
  for (;;) {
    t = x->type;
    if (p->basic && t->kind == 'a' && take(p, "(")) {
      do {
        DValue idx;
        Word addr = x->address;
        t = x->type;
        if (t->kind != 'a' || !t->base || !t->base->size ||
            !parse(p, 1, &idx) || !scalar(&idx) ||
            idx.value >= t->size / t->base->size ||
            idx.value > ((Word)-1 - addr) / t->base->size ||
            !load(p, x, addr + idx.value * t->base->size, t->base))
          return 0;
      } while (take(p, ","));
      if (!take(p, ")"))
        return 0;
    } else if (take(p, "[")) {
      DValue idx;
      Word addr = t->kind == 'a' ? x->address : x->value;
      if ((t->kind != 'p' && t->kind != 'a') || !t->base || !t->base->size ||
          !parse(p, 1, &idx) || !scalar(&idx) || !take(p, "]"))
        return 0;
      if (!p->skip &&
          (!addr || idx.value > ((Word)-1 - addr) / t->base->size ||
           (t->kind == 'a' && idx.value >= t->size / t->base->size)))
        return 0;
      if (!load(p, x, addr + idx.value * t->base->size, t->base))
        return 0;
    } else {
      Member *m;
      if (take(p, "->")) {
        if (t->kind != 'p' || !load(p, x, x->value, t->base))
          return 0;
        t = x->type;
      } else if (!take(p, "."))
        break;
      if (t->kind != 's' || !ident(p, name))
        return 0;
      for (m = t->fields; m && strcmp(m->name, name); m = m->next) {
      }
      if (!m || m->offset > t->size || m->type->size > t->size - m->offset ||
          !load(p, x, x->address + m->offset, m->type))
        return 0;
    }
  }
  return 1;
}
typedef struct {
  const char *token;
  int prec;
  Word op;
} Operator;
static const Operator ops[] = {
    {"||", 1, OR},   {"&&", 2, AND},  {"==", 6, EQ},  {"!=", 6, NE},
    {"<<", 8, SHL},  {">>", 8, SAR},  {"<=", 7, SLE}, {">=", 7, SLE},
    {"<", 7, SLT},   {">", 7, SLT},   {"|", 3, OR},   {"^", 4, XOR},
    {"&", 5, AND},   {"+", 9, ADD},   {"-", 9, SUB},  {"*", 10, MUL},
    {"/", 10, SDIV}, {"%", 10, SREM}, {NULL, 0, 0}};
static const Operator basic_ops[] = {
    {"and", 5, AND}, {"or", 3, OR}, {"xor", 4, XOR}, {"mod", 10, SREM},
    {"<>", 6, NE},   {"=", 6, EQ},  {NULL, 0, 0}};
/** Evaluate watch arithmetic locally without running any guest calls. */
static int decimal(Parser *p, const Operator *o, DValue *x, DValue y) {
  double a, b;
  if (!value_number(p->v, *x, &a) || !value_number(p->v, y, &b))
    return 0;
  x->address = x->value = 0;
  x->type = &computed;
  switch (o->op) {
  case ADD:
    x->number = a + b;
    break;
  case SUB:
    x->number = a - b;
    break;
  case MUL:
    x->number = a * b;
    break;
  case SDIV:
    if (!b)
      return 0;
    x->number = a / b;
    break;
  case EQ:
  case NE:
  case SLT:
  case SLE:
    x->type = &integer;
    x->value = o->op == EQ    ? a == b
               : o->op == NE  ? a != b
               : o->op == SLT ? (o->token[0] == '>' ? a > b : a < b)
                              : (o->token[0] == '>' ? a >= b : a <= b);
    break;
  default:
    return 0;
  }
  return 1;
}
static int parse(Parser *p, int min, DValue *x) {
  if (!atom(p, x))
    return 0;
  for (;;) {
    const Operator *o;
    DValue y;
    Word a, b, op;
    int skip, uns;
    spaces(p);
    for (o = ops; o->token; o++)
      if (!strncmp(p->p, o->token, strlen(o->token)))
        break;
    if (p->basic) {
      const Operator *b;
      for (b = basic_ops; b->token; b++) {
        if (b->op == EQ && (p->assign || !*p->p || p->p[1] == '='))
          continue;
        if (basic_word(p->p, b->token) ||
            (!isalpha((unsigned char)b->token[0]) &&
             !strncmp(p->p, b->token, strlen(b->token)))) {
          o = b;
          break;
        }
      }
    }
    if (o->prec < min)
      return 1;
    if (!p->basic && !scalar(x))
      return 0;
    p->p += strlen(o->token);
    a = x->value;
    op = o->op;
    skip = p->skip;
    if ((o->prec == 1 && a) || (o->prec == 2 && !a))
      p->skip = 1;
    if (!parse(p, o->prec + 1, &y))
      return 0;
    p->skip = skip;
    if (!scalar(x) || !scalar(&y)) {
      if (!p->basic || !decimal(p, o, x, y))
        return 0;
      continue;
    }
    b = y.value;
    x->address = 0;
    if (p->basic && (op == AND || op == OR || op == XOR)) {
      a = !!a;
      b = !!b;
    }
    if (o->prec <= 2) {
      x->value = o->prec == 1 ? (a || b) : (a && b);
      x->type = &integer;
      continue;
    }
    uns = binary_unsigned(op, word_unsigned(x->type->uns, x->type->size),
                          word_unsigned(y.type->uns, y.type->size));
    if (op == ADD && y.type->kind == 'p') {
      DType *left = x->type;
      x->type = y.type;
      y.type = left;
      a = y.value;
      b = x->value;
    }
    if (op == SUB && x->type->kind == 'p' && y.type->kind == 'p') {
      if (!x->type->base || !x->type->base->size)
        return 0;
      x->value = calculate(SDIV, a - b, x->type->base->size);
      x->type = &integer;
      continue;
    }
    if (x->type->kind == 'p' && (op == ADD || op == SUB)) {
      if (!x->type->base || !x->type->base->size || y.type->kind != 'i')
        return 0;
      b *= x->type->base->size;
    } else
      x->type = uns && o->prec != 6 && o->prec != 7 ? &positive : &integer;
    if (uns) {
      if (op == SLT)
        op = ULT;
      if (op == SLE)
        op = ULE;
      if (op == SDIV)
        op = UDIV;
      if (op == SREM)
        op = UREM;
      if (op == SAR)
        op = SHR;
    }
    if (o->prec == 7 && o->token[0] == '>') {
      Word swap = a;
      a = b;
      b = swap;
    }
    if (!skip && arithmetic_error(op, b))
      return 0;
    x->value = skip ? 0 : calculate(op, a, b);
  }
}
int evaluate(View *v, const char *text, int assign, DValue *out) {
  Parser p;
  DValue rhs;
  Word i;
  const char *file =
      locations && v->pc < v->state->size ? locations[v->pc].file : NULL;
  const char *suffix = file ? strrchr(file, '.') : NULL;
  p.basic = suffix && !strcmp(suffix, ".bas");
  p.assign = assign;
  p.p = text;
  p.used = p.skip = 0;
  p.v = v;
  if (!text || !parse(&p, 1, out))
    return 0;
  if (!assign)
    return !*p.p;
  if (!take(&p, "=") || !out->address)
    return 0;
  if (out->type->kind == 'd')
    return value_set_real(v, out, p.p);
  if (!scalar(out) || !parse(&p, 1, &rhs) || !scalar(&rhs) || *p.p)
    return 0;
  for (i = 0; i < out->type->size; i++)
    v->state->vm->memory[out->address + i] =
        (unsigned char)(rhs.value >> (8 * i));
  return value_read(v, out);
}
