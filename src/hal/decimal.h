/** @file
 * @brief Bounded C-locale decimal conversion for guest stdio and stdlib.
 */
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>

/* Code zero parses (string, optional end pointer, double output, unused).
   Formatting takes (double input, output buffer, precision, alternate). */
static int decimal_call(void *ctx, const Word *args, Word *result) {
  const Cvm *vm = ((CvmHal *)ctx)->float_vm;
  Word code = args[0], src = args[1], dest = args[2], unused;
  int saved = errno, n;
  double value;
  char *end, *start;
  char text[400], format[] = "%#.*f";
  if (!code) {
    if (!valid(vm, src, 1) || !valid(vm, args[3], 8) ||
        (dest && !valid(vm, dest, 4)))
      return -1;
    start = (char *)vm->memory + src;
    if (!memchr(start, 0, vm->memory_size - src))
      return -1;
    errno = 0;
    value = strtod(start, &end);
    *result = errno == ERANGE ? 2 : 0;
    errno = saved;
    if (dest)
      put_word(vm, dest, src + (Word)(end - start));
    return write_number(vm, args[3], 1, value, &unused);
  }
  /* A finite binary64 needs at most 309 integral digits, sign, point,
     64 fractional digits and a terminator. Never accept a guest format. */
  if (code > 127 || !strchr("feEgG", (int)code) || args[3] > 64 ||
      read_number(vm, src, 1, &value) || !valid(vm, dest, sizeof text) ||
      strcmp(localeconv()->decimal_point, "."))
    return -1;
  format[4] = (char)code;
  if (!args[4]) {
    format[1] = '%';
    start = format + 1;
  } else
    start = format;
  n = sprintf(text, start, (int)args[3], value);
  errno = saved;
  if (n < 0 || (size_t)n >= sizeof text)
    return -1;
  memcpy(vm->memory + dest, text, (size_t)n + 1);
  *result = (Word)n;
  return 0;
}
