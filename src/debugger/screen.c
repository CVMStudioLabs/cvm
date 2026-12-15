#include "screen.h"
#include <stdlib.h>
#include <string.h>
#if defined(__unix__) || defined(__APPLE__)
#include <sys/ioctl.h>
#endif
static int dimension(const char *key, int fallback, int maximum) {
  const char *str = getenv(key);
  long n = str ? strtol(str, NULL, 10) : 0;
  return n > maximum ? maximum : n > 0 ? (int)n : fallback;
}
static void layout(Screen *s, int ansi) {
  int rows = dimension("LINES", 24, SCREEN_ROWS);
  int cols = dimension("COLUMNS", 100, SCREEN_COLS);
#ifdef TIOCGWINSZ
  struct winsize w;
  if (ansi && !ioctl(2, TIOCGWINSZ, &w) && w.ws_row && w.ws_col) {
    rows = w.ws_row;
    cols = w.ws_col;
  }
#endif
  s->height = rows < 12 && ansi ? 0 : rows < 16 ? 8 : rows - rows / 3;
  if (s->height > SCREEN_ROWS)
    s->height = SCREEN_ROWS;
  s->width = cols > SCREEN_COLS ? SCREEN_COLS : cols;
  s->divider = s->width >= 64 ? s->width * 2 / 3 : s->width;
}
/* The renderer owns terminal escapes. Source text only supplies printable
 * cells. */
static void put(Screen *s, int row, int col, const char *text) {
  while (*text && col < s->width) {
    unsigned char c = (unsigned char)*text++;
    if (c == '\n' || c == '\r')
      break;
    if (c == '\t') {
      do
        s->rows[row][col++] = ' ';
      while (col < s->width && col % 4);
    } else
      s->rows[row][col++] = (c >= 32 && c <= 126) ? (char)c : '?';
  }
}
static void local_row(void *context, const char *text) {
  Screen *s = (Screen *)context;
  if (s->next < s->height - 1)
    put(s, s->next++, s->divider + 2, text);
}
void screen_note(Screen *s, const char *text) {
  if (s->divider < s->width)
    local_row(s, text);
}
/** Compose a source window for the selected stack frame. */
void screen_build(Screen *s, View *v, int ansi, const unsigned char *breaks,
                  const char *status) {
  char buf[8192];
  Word pc = v->pc, frame = v->frame, count = v->state->size;
  Location *loc = locations && pc < count ? locations + pc : NULL;
  FILE *f;
  Word first, i = 0;
  int row;
  memset(s, 0, sizeof *s);
  layout(s, ansi);
  if (!s->height)
    return;
  for (row = 0; row < s->height; row++)
    memset(s->rows[row], ' ', s->width);
  sprintf(buf, " CVM   %-8.8s   pc %-8lu frame %-5lu ", status,
          (unsigned long)pc, (unsigned long)frame);
  put(s, 0, 0, buf);
  put(s, 0, 44, loc && loc->function ? loc->function : "bytecode");
  put(s, s->height - 1, 0,
      " s step   n next   c continue   finish   bt   locals   p expr   help   "
      "q quit");
  if (!loc || !loc->file) {
    put(s, 1, 1, "No source map for this PC. Use disasm or build with -g.");
    goto sidebar;
  }
  put(s, 1, 1, loc->file);
  f = fopen(loc->file, "r");
  if (!f) {
    put(s, 3, 2, "Source unavailable");
    goto sidebar;
  }
  first = loc->line > (Word)(s->height - 3) / 2
              ? loc->line - (Word)(s->height - 3) / 2
              : 1;
  while (fgets(buf, sizeof buf, f)) {
    char label[32];
    ++i;
    if (i < first)
      continue;
    if (i - first >= (Word)(s->height - 3))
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
        locations[i].line - first < (Word)(s->height - 3) &&
        !strcmp(loc->file, locations[i].file))
      s->rows[2 + locations[i].line - first][0] = '*';
sidebar:
  if (s->divider == s->width)
    return;
  for (row = 1; row < s->height - 1; row++) {
    memset(s->rows[row] + s->divider, ' ', s->width - s->divider);
    s->rows[row][s->divider] = '|';
  }
  s->next = 1;
  local_row(s, "Locals and arguments");
  values_preview(v, local_row, s);
  if (s->next == 2)
    local_row(s, "(none)");
  local_row(s, "");
  local_row(s, "Call stack");
  for (i = 0; i <= v->state->depth && s->next < s->height - 1; i++) {
    Word at =
        i ? v->state->vm->frames[v->state->depth - i].pc - 1 : v->state->pc;
    const char *name = locations && at < count ? locations[at].function : NULL;
    sprintf(buf, "%c#%lu %.512s @%lu", frame == i ? '>' : ' ', (unsigned long)i,
            name ? name : "?", (unsigned long)at);
    local_row(s, buf);
  }
}
void screen_render(const Screen *s, FILE *output, int ansi) {
  int i;
  static int previous = -1;
  if (ansi && previous != s->height) {
    previous = s->height;
    fprintf(output, "\033[r\033[2J\033[%d;r\033[%d;1H", previous + 1,
            previous + 1);
  }
  if (ansi)
    fputs("\0337", output);
  for (i = 0; i < s->height; i++) {
    if (ansi)
      fprintf(output, "\033[%d;1H\033[2K%s", i + 1,
              i == s->current && i           ? "\033[7m"
              : i == 0 || i == s->height - 1 ? "\033[1;36m"
                                             : "");
    fputs(s->rows[i], output);
    fputs(ansi ? "\033[0m" : "\n", output);
  }
  if (ansi)
    fputs("\0338", output);
  fflush(output);
}
