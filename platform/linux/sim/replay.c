/** @file
 * @brief Deterministic simulator inputs and monochrome screen snapshots.
 */
#include "sim.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

static int unsigned_field(const char *text, int base, Word *value) {
  char *end;
  unsigned long n;
  if (!text || *text == '-')
    return 0;
  errno = 0;
  n = strtoul(text, &end, base);
  if (errno || end == text || *end || n > 4294967295UL)
    return 0;
  *value = (Word)n;
  return 1;
}

static int parse_change(Sim *s, char *line) {
  const char *sep = " \t\r\n";
  char *field = strtok(line, sep), *end;
  SimChange *item;
  CvmSimControl input;
  unsigned i;
  long value;
  if (!field || *field == '#')
    return 1;
  if (s->changes == SIM_CHANGES)
    return 0;
  item = &s->trace[s->changes];
  if (!unsigned_field(field, 10, &item->time) ||
      (s->changes && item->time < item[-1].time))
    return 0;
  field = strtok(NULL, sep);
  if (!field)
    return 0;
  if (!strcmp(field, "event")) {
    item->kind = INPUT_EVENT;
    item->event.timestamp_ms = item->time;
    if (!unsigned_field(strtok(NULL, sep), 0, &item->event.kind) ||
        !unsigned_field(strtok(NULL, sep), 0, &item->event.source) ||
        !unsigned_field(strtok(NULL, sep), 0, &item->event.value) ||
        strtok(NULL, sep))
      return 0;
    s->changes++;
    return 1;
  }
  if (!strcmp(field, "gpio")) {
    item->kind = INPUT_GPIO;
    if (!unsigned_field(strtok(NULL, sep), 0, &item->address) ||
        strtok(NULL, sep))
      return 0;
    s->changes++;
    return 1;
  }
  item->kind = INPUT_CONTROL;
  if (!unsigned_field(field, 0, &item->address))
    return 0;
  field = strtok(NULL, sep);
  if (!field)
    return 0;
  for (i = 0;; i++) {
    if (cvm_sim_control(&s->bus, item->address, i, &input))
      return 0;
    if (!strcmp(field, input.name))
      break;
  }
  item->name = input.name;
  field = strtok(NULL, sep);
  if (!field || strtok(NULL, sep))
    return 0;
  errno = 0;
  value = strtol(field, &end, 10);
  if (errno || *end || value < input.minimum || value > input.maximum)
    return 0;
  item->value = (int)value;
  s->changes++;
  return 1;
}

int sim_load_trace(Sim *s, const char *path) {
  FILE *file = fopen(path, "rb");
  char line[256];
  unsigned number = 0;
  int ok = 1;
  if (!file) {
    perror(path);
    return 0;
  }
  while (fgets(line, sizeof line, file)) {
    number++;
    if ((!strchr(line, '\n') && !feof(file)) || !parse_change(s, line)) {
      fprintf(stderr, "%s:%u: invalid simulation input\n", path, number);
      ok = 0;
      break;
    }
  }
  if (ferror(file))
    ok = 0;
  fclose(file);
  return ok;
}

/* Consume all changes crossed by a single delay, including ties. The
   trace runs once even when the millisecond counter later wraps. */
void sim_advance(Sim *s, Word delta) {
  while (s->next_change < s->changes) {
    SimChange *item = &s->trace[s->next_change];
    if (item->time - s->millis > delta)
      break;
    if (item->kind == INPUT_EVENT)
      cvm_event_post(&s->events, &item->event);
    else if (item->kind == INPUT_GPIO)
      s->input = item->address;
    else
      cvm_sim_set(&s->bus, item->address, item->name, item->value);
    s->next_change++;
  }
  s->millis += delta;
}

int sim_frame(const Sim *s, FILE *file) {
  unsigned x, y, i;
  if (fputs("P4\n128 64\n", file) == EOF)
    return 0;
  for (y = 0; y < 64; y++) {
    for (x = 0; x < 128; x += 8) {
      int bits = 0;
      for (i = 0; i < 8; i++)
        bits = bits * 2 + cvm_sim_pixel(&s->display, x + i, y);
      if (putc(bits, file) == EOF)
        return 0;
    }
  }
  return !ferror(file);
}

/* Crop empty margins, retaining full resolution for small labels. */
void sim_preview(const Sim *s, FILE *file) {
  unsigned x, y, left = 128, top = 64, right = 0, bottom = 0;
  for (y = 0; y < 64; y++)
    for (x = 0; x < 128; x++)
      if (cvm_sim_pixel(&s->display, x, y)) {
        if (x < left)
          left = x;
        if (y < top)
          top = y;
        if (x > right)
          right = x;
        if (y > bottom)
          bottom = y;
      }
  if (left == 128) {
    fputs("SSD1306 blank\n", file);
    return;
  }
  fprintf(file, "SSD1306 (%u,%u)..(%u,%u)\n", left, top, right, bottom);
  for (y = top; y <= bottom; y++) {
    fputc('|', file);
    for (x = left; x <= right; x++) {
      int c = cvm_sim_pixel(&s->display, x, y) ? '#' : ' ';
      fputc(c, file);
      if (right - left < 38)
        fputc(c, file);
    }
    fputs("|\n", file);
  }
}
