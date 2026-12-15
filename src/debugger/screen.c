#include "screen.h"
#include <string.h>
/* The renderer owns terminal escapes. Source text only supplies printable
 * cells. */
static void put(Screen *s, int row, int col, const char *text) {
  while (*text && col < SCREEN_COLS) {
    unsigned char c = (unsigned char)*text++;
    if (c == '\n' || c == '\r')
      break;
    if (c == '\t') {
      do
        s->rows[row][col++] = ' ';
      while (col < SCREEN_COLS && col % 4);
    } else
      s->rows[row][col++] = (c >= 32 && c <= 126) ? (char)c : '?';
  }
}
void screen_build(Screen *s, Word pc, Word frame, Word count,
                  const unsigned char *breaks, const char *status) {
  char buf[8192];
  Location *loc = locations && pc < count ? locations + pc : NULL;
  FILE *f;
  Word first, i = 0;
  int row;
  memset(s, 0, sizeof *s);
  for (row = 0; row < SCREEN_ROWS; row++)
    memset(s->rows[row], ' ', SCREEN_COLS);
  sprintf(buf, " CVM   %-8.8s   pc %-8lu frame %-5lu ", status,
          (unsigned long)pc, (unsigned long)frame);
  put(s, 0, 0, buf);
  put(s, 0, 44, loc && loc->function ? loc->function : "bytecode");
  put(s, 11, 0,
      " s step   n next   c continue   finish   bt   locals   p expr   help   "
      "q quit");
  if (!loc || !loc->file) {
    put(s, 1, 1, "No source map for this PC. Use disasm or build with -g.");
    return;
  }
  put(s, 1, 1, loc->file);
  f = fopen(loc->file, "r");
  if (!f) {
    put(s, 3, 2, "Source unavailable");
    return;
  }
  first = loc->line > 4 ? loc->line - 4 : 1;
  while (fgets(buf, sizeof buf, f)) {
    char label[32];
    ++i;
    if (i < first)
      continue;
    if (i - first >= 9)
      break;
    row = (int)(i - first) + 2;
    if (i == loc->line)
      s->current = row;
    sprintf(label, " %c %6lu | ", i == loc->line ? '>' : ' ', (unsigned long)i);
    put(s, row, 0, label);
    put(s, row, 12, buf);
  }
  fclose(f);
  for (i = 1; i < count; i++)
    if (breaks[i] && locations[i].file && locations[i].line >= first &&
        locations[i].line - first < 9 && !strcmp(loc->file, locations[i].file))
      s->rows[2 + locations[i].line - first][0] = '*';
}
void screen_render(const Screen *s, FILE *output, int ansi) {
  int i;
  if (ansi)
    fputs("\0337", output);
  for (i = 0; i < SCREEN_ROWS; i++) {
    if (ansi)
      fprintf(output, "\033[%d;1H\033[2K%s", i + 1,
              i == s->current && i ? "\033[7m"
              : i == 0 || i == 11  ? "\033[1;36m"
                                   : "");
    fputs(s->rows[i], output);
    fputs(ansi ? "\033[0m" : "\n", output);
  }
  if (ansi)
    fputs("\0338", output);
  fflush(output);
}
