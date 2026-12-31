/** @file
 * @brief Structured BASIC front end for the shared CVM register IR.
 *
 * Debug frames have stable local offsets. At -O2 eligible integers live in registers. LET stores a value
 * after its right side has been evaluated. No C syntax tree is involved.
 */
#include "cvm_devices.h"
#include "cvm_ir.h"
#include "tool_version.h"
#include <ctype.h>
#include <stdlib.h>

#define LIMIT 128
static char line[4096], *cursor, *path;
/* Match the unconfigured SSD1306 simulator and C header. */
static int oled_address = 0x3c;
static int imported = -1;
static int pico_limit, row, debug, compact = 1, level = -1, sites = 1;
static Record *first, **tail = &first, *entry;
static int registers, variables, returned, functions, depth;
static char names[LIMIT][64];
#include "basic/scanner.h"

#include "basic/symbols.h"

#include "basic/emit.h"

#include "basic/data.h"

#include "basic/numbers.h"

#include "basic/expression.h"

#include "basic/blocks.h"

#include "basic/input.h"

#include "basic/statement.h"
/** Compile one BASIC translation unit into a relocatable CVM object. */
static void parse_line(void) {
  int saved_depth = depth;
  int saved_variables = variables;
  Record *saved_entry = entry;
  recovering = 1;
  if (setjmp(recovery) == 0)
    statement();
  else {
    /* A failed statement cannot open a block or introduce a binding.
       No object will be optimized or published after an error. */
    if (entry == saved_entry) {
      depth = saved_depth;
      variables = saved_variables;
    } else
      depth = 0;
  }
  recovering = 0;
}
int main(int argc, char **argv) {
  int i, c, n = 0;
  FILE *input;
  if (version_requested(argc, argv))
    return 0;
  for (i = 1; i < argc - 1; ++i) {
    if (!strcmp(argv[i], "--session-globals") && i + 2 < argc) {
      char *end;
      long nimports = strtol(argv[++i], &end, 10);
      if (*end || nimports < 0 || nimports > LIMIT)
        return 1;
      imported = (int)nimports;
    } else if (!strncmp(argv[i], "-DCVM_OLED_ADDRESS=", sizeof("-DCVM_OLED_ADDRESS=") - 1)) {
      const char *value = strchr(argv[i], '=') + 1;
      if (!strcmp(value, "60") || !strcmp(value, "0x3c") || !strcmp(value, "0x3C"))
        oled_address = 60;
      else if (!strcmp(value, "61") || !strcmp(value, "0x3d") || !strcmp(value, "0x3D"))
        oled_address = 61;
      else {
        fputs("CVM_OLED_ADDRESS must be 60 (0x3c) or 61 (0x3d)\n", stderr);
        return 1;
      }
    } else if (!strcmp(argv[i], "--basic-pico2"))
      pico_limit = 1;
    else if (!strcmp(argv[i], "-g"))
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
    fputs("usage: cvmbasic [-DCVM_OLED_ADDRESS=n] [--basic-pico2] [-g] [-O0|-O1|-O2] [-mcvm1|-mcvm2] "
          "file.bas\n",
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
    parse_line();
    cursor = line;
    ++row;
    n = 0;
  }
  if (ferror(input))
    fail("read error");
  fclose(input);
  line[n] = 0;
  parse_line();
  if (errors)
    return 1;
  if (depth)
    unclosed();
  if (automatic)
    finish();
  if (entry || !functions)
    fail("expected complete function");
  puts(compact ? "CVO2" : "CVO1");
  if (debug)
    puts("G T 1 i 4 0 0\nG T 2 t 4 0 0\nG T 3 q 4 0 0\nG T 4 r 4 0 0");
  if (imported > globals)
    fail("missing session globals");
  for (i = imported < 0 ? 0 : imported; i < globals; i++) {
    printf(imported < 0 ? "D .shared%d 4\n" : "D __shared%d 4\n", i);
    if (debug && imported >= 0)
      printf("G D __shared%d g 1 %d %s\n", i, i + 1, global_names[i]);
  }
  write_text();
  return cvm_ir_write(stdout, first, debug);
}
