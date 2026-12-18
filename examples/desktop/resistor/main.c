/** @file main.c
 *  @brief Read one resistance per line and print four-band color codes.
 */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bands.h"

/**
 * @brief Parse one decimal value and display its label or a diagnostic.
 * @param line Null-terminated input with optional surrounding whitespace.
 */
static void print_label(const char *line) {
  char *end;
  long ohms;
  Bands bands;

  errno = 0;
  ohms = strtol(line, &end, 10);
  if (end == line || errno == ERANGE || end[strspn(end, " \t\r\n")] != '\0') {
    puts("Enter a whole number of ohms.");
    return;
  }

  if (!encode_bands(ohms, &bands)) {
    puts("Use 10 to 99000000 ohms with at most two significant digits.");
    return;
  }

  printf("%ld ohms: %s %s %s gold\n", ohms, bands.first,
         bands.second, bands.multiplier);
}

/**
 * @brief Process standard input or demonstrate three values on immediate EOF.
 * @return Zero on success, one on input failure.
 */
int main(void) {
  char line[64];
  int received = 0;
  int ch;

  puts("Resistor labels (+/-5%). Enter ohms, one value per line.");
  while (fgets(line, sizeof line, stdin)) {
    received = 1;
    if (!strchr(line, '\n')) {
      ch = fgetc(stdin);
      if (ch != EOF && ch != '\n') {
        while (ch != EOF && ch != '\n')
          ch = fgetc(stdin);
        puts("Input line too long.");
        continue;
      }
    }
    print_label(line);
  }

  if (ferror(stdin))
    return 1;
  if (!received) {
    print_label("220");
    print_label("4700");
    print_label("1000000");
  }
  return 0;
}
