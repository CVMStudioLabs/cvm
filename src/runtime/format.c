/** @file
 * @brief Formatting shared by bounded strings and the console.
 */
#include <cvm_devices.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

typedef struct {
  char *buffer;
  unsigned capacity;
  int count;
  FILE *stream;
} Output;

static void emit(Output *out, int c) {
  if (out->count < 0)
    return;
  if (out->count == INT_MAX) {
    out->count = -1;
    return;
  }
  if (out->stream) {
    if (fputc(c, out->stream) == EOF) {
      out->count = -1;
      return;
    }
  } else if ((unsigned)out->count + 1 < out->capacity)
    out->buffer[out->count] = c;
  out->count++;
}

static void repeat(Output *out, int c, int count) {
  while (count > 0 && out->count >= 0) {
    if (!out->stream && (unsigned)out->count + 1 >= out->capacity) {
      if (count > INT_MAX - out->count)
        out->count = -1;
      else
        out->count += count;
      return;
    }
    emit(out, c);
    count--;
  }
}

static int decimal(const char **p) {
  int n = 0;
  while (**p >= '0' && **p <= '9') {
    int digit = **p - '0';
    if (n > (INT_MAX - digit) / 10)
      return -1;
    n = n * 10 + digit;
    (*p)++;
  }
  return n;
}

static int format(Output *out, const char *fmt, va_list args) {
  while (*fmt && out->count >= 0) {
    int left = 0, zero = 0, plus = 0, space = 0, alt = 0;
    int width, precision = -1, length = 0, padding, zeros = 0;
    int code, base = 10, n = 0, prefix = 0, sign = 0;
    unsigned value;
    char digits[34];
#ifndef CVM_NO_FLOAT
    char real[400];
#endif
    const char *text = digits + 34;
    const char *alphabet = "0123456789abcdef";
    if (*fmt != '%') {
      emit(out, *fmt++);
      continue;
    }
    fmt++;
    while (*fmt && strchr("-+ #0", *fmt)) {
      if (*fmt == '-')
        left = 1;
      if (*fmt == '+')
        plus = 1;
      if (*fmt == ' ')
        space = 1;
      if (*fmt == '#')
        alt = 1;
      if (*fmt == '0')
        zero = 1;
      fmt++;
    }
    if (*fmt == '*') {
      fmt++;
      width = va_arg(args, int);
      if (width == INT_MIN)
        return -1;
      if (width < 0) {
        left = 1;
        width = -width;
      }
    } else {
      width = decimal(&fmt);
      if (width < 0)
        return -1;
    }
    if (*fmt == '.') {
      fmt++;
      if (*fmt == '*') {
        fmt++;
        precision = va_arg(args, int);
      } else {
        precision = decimal(&fmt);
        if (precision < 0)
          return -1;
      }
    }
    if (*fmt == 'h' || *fmt == 'l' || *fmt == 'z' || *fmt == 'L')
      length = *fmt++;
    code = *fmt++;
    if (!code)
      return -1;
    if (code == 'n') {
      if (length == 'h')
        *va_arg(args, short *) = out->count;
      else
        *va_arg(args, int *) = out->count;
      continue;
    }
#ifndef CVM_NO_FLOAT
    if (strchr("feEgG", code)) {
      double number;
      if (precision > 64) return -1;
      number = va_arg(args, double);
      if (precision < 0) precision = 6;
      n = __cvm_native(CVM_DECIMAL_OP, code, &number, real, precision, alt);
      text = real;
      if (*text == '-') {
        sign = *text++;
        n--;
      } else if (plus)
        sign = '+';
      else if (space)
        sign = ' ';
      if (zero && !left && width > n + !!sign && *text >= '0' && *text <= '9')
        zeros = width - n - !!sign;
    } else
#endif
    if (code == 's') {
      text = va_arg(args, char *);
      while ((precision < 0 || n < precision) && text[n])
        n++;
    } else if (code == 'c' || code == '%') {
      digits[0] = code == '%' ? '%' : va_arg(args, int);
      text = digits;
      n = 1;
    } else {
      if (!strchr("diuoxXp", code))
        return -1;
      value = va_arg(args, unsigned);
      if (code == 'd' || code == 'i') {
        if (length == 'h')
          value = (short)value;
        if ((int)value < 0) {
          sign = '-';
          value = 0u - value;
        } else if (plus)
          sign = '+';
        else if (space)
          sign = ' ';
      } else if (length == 'h')
        value = (unsigned short)value;
      if (code == 'o')
        base = 8;
      if (code == 'X')
        alphabet = "0123456789ABCDEF";
      if (code == 'x' || code == 'X' || code == 'p') {
        base = 16;
        prefix = (value && alt) || code == 'p';
      }
      if (value || precision != 0)
        do {
          digits[33 - n++] = alphabet[value % base];
          value /= base;
        } while (value);
      text = digits + 34 - n;
      if (precision > n)
        zeros = precision - n;
      else if (alt && base == 8 && (!n || *text != '0'))
        zeros = 1;
      if (zero && !left && precision < 0 && width > n + !!sign + 2 * prefix)
        zeros = width - n - !!sign - 2 * prefix;
    }
    padding = width - n - zeros;
    if (padding > 0)
      padding -= !!sign + 2 * prefix;
    if (!left)
      repeat(out, ' ', padding);
    if (sign)
      emit(out, sign);
    if (prefix) {
      emit(out, '0');
      emit(out, code == 'X' ? 'X' : 'x');
    }
    repeat(out, '0', zeros);
    while (n-- > 0)
      emit(out, *text++);
    if (left)
      repeat(out, ' ', padding);
  }
  return out->count;
}

int vsnprintf(char *s, size_t size, const char *fmt, va_list args) {
  Output out;
  int n;
  out.buffer = s;
  out.capacity = size;
  out.count = 0;
  out.stream = NULL;
  n = format(&out, fmt, args);
  if (size)
    s[(unsigned)out.count < size ? out.count : size - 1] = 0;
  return n;
}

int vsprintf(char *s, const char *fmt, va_list args) {
  return vsnprintf(s, UINT_MAX, fmt, args);
}

int vfprintf(FILE *stream, const char *fmt, va_list args) {
  Output out;
  out.count = 0;
  out.stream = stream;
  return format(&out, fmt, args);
}

int snprintf(char *s, size_t size, const char *fmt, ...) {
  va_list args;
  int n;
  va_start(args, fmt);
  n = vsnprintf(s, size, fmt, args);
  va_end(args);
  return n;
}

int sprintf(char *s, const char *fmt, ...) {
  va_list args;
  int n;
  va_start(args, fmt);
  n = vsprintf(s, fmt, args);
  va_end(args);
  return n;
}

int printf(const char *fmt, ...) {
  va_list args;
  int n;
  va_start(args, fmt);
  n = vprintf(fmt, args);
  va_end(args);
  return n;
}

int vprintf(const char *fmt, va_list args) {
  return vfprintf(stdout, fmt, args);
}

int fprintf(FILE *stream, const char *fmt, ...) {
  va_list args;
  int n;
  va_start(args, fmt);
  n = vfprintf(stream, fmt, args);
  va_end(args);
  return n;
}
