/** @file
 * @brief Formatted input uses the same one-byte lookahead on files and strings.
 */
#include <ctype.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

typedef struct {
  FILE *file;
  const unsigned char *text;
  int count;
} Input;

static int take(Input *in) {
  int c;
  if (in->file)
    c = fgetc(in->file);
  else if (*in->text)
    c = *in->text++;
  else
    c = EOF;
  if (c != EOF)
    in->count++;
  return c;
}

static void back(Input *in, int c) {
  if (c == EOF)
    return;
  if (in->file)
    ungetc(c, in->file);
  else
    in->text--;
  in->count--;
}

static void spaces(Input *in) {
  int c;
  do
    c = take(in);
  while (isspace(c));
  back(in, c);
}

static int digit(int c) {
  if (isdigit(c))
    return c - '0';
  if (c >= 'a' && c <= 'f')
    return c - 'a' + 10;
  if (c >= 'A' && c <= 'F')
    return c - 'A' + 10;
  return 16;
}

static int number(Input *in, int code, int width, unsigned *result) {
  int base = 10, negative = 0, any = 0;
  int c = take(in);
  unsigned n = 0;
  if (c == EOF)
    return EOF;
  if (c == '-' || c == '+') {
    negative = c == '-';
    if (!--width)
      return 0;
    c = take(in);
  }
  if (code == 'x' || code == 'X' || code == 'p')
    base = 16;
  if (code == 'o')
    base = 8;
  if (c == '0' && (base == 16 || code == 'i')) {
    any = 1;
    if (code == 'i')
      base = 8;
    if (--width) {
      c = take(in);
      if (c == 'x' || c == 'X') {
        base = 16;
        any = 0;
        if (--width)
          c = take(in);
      }
    }
  }
  while (width) {
    int d = digit(c);
    if (d >= base) {
      back(in, c);
      break;
    }
    n = n * base + d;
    any = 1;
    if (--width)
      c = take(in);
  }
  *result = negative ? 0u - n : n;
  return any;
}

#ifndef CVM_NO_FLOAT
static int real_number(Input *in, int width, double *out) {
  char token[128], *end;
  int n = 0, c, point = 0, exponent = 0, digits = 0, sign = 1;
  while (n < width) {
    c = take(in);
    if (c == EOF && !n) return EOF;
    if (isdigit(c)) {
      digits++;
      sign = 0;
    } else if (sign && (c == '+' || c == '-'))
      sign = 0;
    else if (c == '.' && !point && !exponent) {
      point = 1;
      sign = 0;
    } else if ((c == 'e' || c == 'E') && digits && !exponent) {
      exponent = sign = 1;
      digits = 0;
    } else {
      back(in, c);
      break;
    }
    if (n == 127) return 0;
    token[n++] = c;
  }
  if (!digits) return 0;
  token[n] = 0;
  *out = strtod(token, &end);
  return end == token + n;
}
#endif

static const char *scanset(const char *p, unsigned char *set) {
  int invert = *p == '^';
  int i;
  if (invert)
    p++;
  for (i = 0; i < 256; i++)
    set[i] = invert;
  do {
    int first = (unsigned char)*p++;
    if (!first)
      return NULL;
    set[first] = !invert;
    if (*p == '-' && p[1] && p[1] != ']' && (unsigned char)p[1] >= first) {
      for (i = first; i <= (unsigned char)p[1]; i++)
        set[i] = !invert;
      p += 2;
    }
  } while (*p != ']');
  return p + 1;
}

static int scan(Input *in, const char *fmt, va_list args) {
  int assignments = 0, converted = 0;
  while (*fmt) {
    int c, code, skip = 0, width = 0, length = 0;
    unsigned value;
    unsigned char set[256];
    char *dest = NULL;
    if (isspace(*fmt)) {
      fmt++;
      spaces(in);
      continue;
    }
    if (*fmt != '%' || fmt[1] == '%') {
      if (*fmt == '%')
        fmt++;
      c = take(in);
      if (c == EOF)
        return converted ? assignments : EOF;
      if (c != (unsigned char)*fmt++) {
        back(in, c);
        break;
      }
      continue;
    }
    fmt++;
    if (*fmt == '*') {
      fmt++;
      skip = 1;
    }
    while (isdigit(*fmt)) {
      int d = *fmt++ - '0';
      if (width > (INT_MAX - d) / 10)
        return assignments;
      width = width * 10 + d;
    }
    if (*fmt == 'h' || *fmt == 'l' || *fmt == 'z' || *fmt == 'L')
      length = *fmt++;
    code = *fmt++;
    if (!code)
      break;
    if (!width)
      width = code == 'c' ? 1 : INT_MAX;
    if (code != 'c' && code != '[' && code != 'n')
      spaces(in);
#ifndef CVM_NO_FLOAT
    if (strchr("feEgG", code)) {
      double real;
      c = real_number(in, width, &real);
      if (c == EOF) return converted ? assignments : EOF;
      if (!c) break;
      if (!skip) {
        if (length == 'l' || length == 'L')
          *va_arg(args, double *) = real;
        else
          *va_arg(args, float *) = (float)real;
      }
    } else
#endif
    if (code == 's' || code == 'c' || code == '[') {
      int n = 0;
      if (code == '[') {
        fmt = scanset(fmt, set);
        if (!fmt)
          break;
      }
      if (!skip)
        dest = va_arg(args, char *);
      while (n < width) {
        c = take(in);
        if (c == EOF) {
          if (!n || code == 'c')
            return converted ? assignments : EOF;
          break;
        }
        if ((code == 's' && isspace(c)) || (code == '[' && !set[c])) {
          back(in, c);
          break;
        }
        if (!skip)
          dest[n] = c;
        n++;
      }
      if (!n)
        break;
      if (!skip && code != 'c')
        dest[n] = 0;
    } else {
      if (code == 'n')
        value = in->count;
      else {
        if (!strchr("diouxXp", code))
          break;
        c = number(in, code, width, &value);
        if (c == EOF)
          return converted ? assignments : EOF;
        if (!c)
          break;
      }
      if (!skip) {
        if (length == 'h')
          *va_arg(args, short *) = value;
        else
          *va_arg(args, unsigned *) = value;
      }
    }
    converted = 1;
    if (!skip && code != 'n')
      assignments++;
  }
  return assignments;
}

int vfscanf(FILE *f, const char *fmt, va_list args) {
  Input in;
  in.file = f;
  in.count = 0;
  return scan(&in, fmt, args);
}

int vscanf(const char *fmt, va_list args) { return vfscanf(stdin, fmt, args); }

int vsscanf(const char *s, const char *fmt, va_list args) {
  Input in;
  in.file = NULL;
  in.text = (const unsigned char *)s;
  in.count = 0;
  return scan(&in, fmt, args);
}

int fscanf(FILE *f, const char *fmt, ...) {
  int n;
  va_list args;
  va_start(args, fmt);
  n = vfscanf(f, fmt, args);
  va_end(args);
  return n;
}

int scanf(const char *fmt, ...) {
  int n;
  va_list args;
  va_start(args, fmt);
  n = vscanf(fmt, args);
  va_end(args);
  return n;
}

int sscanf(const char *s, const char *fmt, ...) {
  int n;
  va_list args;
  va_start(args, fmt);
  n = vsscanf(s, fmt, args);
  va_end(args);
  return n;
}
