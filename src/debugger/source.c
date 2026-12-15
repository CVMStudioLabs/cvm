#include "source.h"
#include "values.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

Location *locations;
static Word size;
static char *copy(const char *s) {
  char *p = malloc(strlen(s) + 1);
  if (!p) {
    fputs("out of memory\n", stderr);
    exit(125);
  }
  return strcpy(p, s);
}
void source_free(void) {
  Word i;
  values_free();
  if (!locations)
    return;
  for (i = 0; i < size; i++) {
    free(locations[i].file);
    if (locations[i].entry == i)
      free(locations[i].function);
  }
  free(locations);
  locations = NULL;
  size = 0;
}

int source_load(const char *path, const unsigned char *image, size_t length,
                Word count) {
  FILE *f;
  char *name, buf[8448], kind, extra, *fn = NULL;
  size_t n = strlen(path), j;
  unsigned long pc, unit, line, expected;
  int pos, ok = 0;
  Word hash = 2166136261UL, entry = 0, last = 0;
  name = malloc(n + 6);
  if (!name)
    return 0;
  strcpy(name, path);
  if (n >= 4 && !strcmp(name + n - 4, ".cvm"))
    n -= 4;
  strcpy(name + n, ".cvmd");
  f = fopen(name, "r");
  free(name);
  if (!f)
    return 0;
  size = count;
  locations = calloc(count, sizeof *locations);
  if (!locations || !fgets(buf, sizeof buf, f) || strcmp(buf, "CVMD1\n"))
    goto done;
  while (fgets(buf, sizeof buf, f)) {
    if (!strchr(buf, '\n'))
      break;
    buf[strcspn(buf, "\n")] = 0;
    if (sscanf(buf, "END %lu %lx %c", &pc, &expected, &extra) == 2) {
      for (j = 0; j < length; j++)
        hash = (hash ^ image[j]) * (Word)16777619;
      ok = pc == count && expected == hash && fgetc(f) == EOF && !ferror(f);
      break;
    }
    if (sscanf(buf, "%lu %lu %c%n", &pc, &unit, &kind, &pos) != 3 || !pc ||
        pc > count || !unit || unit > 4294967295UL || buf[pos] != ' ')
      break;
    ++pos;
    if (kind != 'S' && kind != 'F') {
      if (!value_record((Word)pc, (Word)unit, kind, buf + pos))
        break;
      continue;
    }
    if (pc >= count)
      break;
    if (unit != last) {
      fn = NULL;
      entry = 0;
      last = (Word)unit;
    }
    if (kind == 'F' && buf[pos] && !locations[pc].function) {
      entry = (Word)pc;
      fn = copy(buf + pos);
      locations[pc].entry = entry;
      locations[pc].function = fn;
    } else if (kind == 'S' && !locations[pc].file) {
      int off;
      if (sscanf(buf + pos, "%lu%n", &line, &off) != 1 || !line ||
          line > 4294967295UL || buf[pos + off] != ' ' || !buf[pos + off + 1])
        break;
      locations[pc].file = copy(buf + pos + off + 1);
      locations[pc].line = (Word)line;
      locations[pc].unit = (Word)unit;
      locations[pc].entry = entry;
      locations[pc].function = fn;
    } else
      break;
  }
done:
  fclose(f);
  if (!ok) {
    source_free();
    fputs("ignoring invalid or mismatched debug map\n", stderr);
  }
  return ok;
}
void source_show(Word pc) {
  Location *l;
  if (!locations || pc >= size || !locations[pc].file)
    return;
  l = locations + pc;
  fprintf(stderr, "%s at %s:%lu\n", l->function ? l->function : "?", l->file,
          (unsigned long)l->line);
}
void source_list(Word pc) {
  FILE *f;
  char buf[8192];
  Word i = 0;
  Location *l;
  if (!locations || pc >= size) {
    fputs("source unavailable\n", stderr);
    return;
  }
  l = locations + pc;
  if (!l->file || !(f = fopen(l->file, "r"))) {
    fputs("source unavailable\n", stderr);
    return;
  }
  while (fgets(buf, sizeof buf, f)) {
    ++i;
    if (i >= l->line && i - l->line > 3)
      break;
    if (i < l->line && l->line - i > 3)
      continue;
    fprintf(stderr, "%c %5lu  %s", i == l->line ? '>' : ' ', (unsigned long)i,
            buf);
    if (!strchr(buf, '\n'))
      fputc('\n', stderr);
  }
  fclose(f);
}
void source_functions(void) {
  Word i;
  for (i = 1; i < size; i++)
    if (locations[i].entry == i && locations[i].function) {
      fprintf(stderr, "pc %lu ", (unsigned long)i);
      source_show(i);
    }
}
int source_find(const char *name, Word *pc) {
  const char *sep = strrchr(name, ':');
  Word i, found = 0;
  unsigned long line = 0;
  if (sep) {
    char *end;
    errno = 0;
    line = strtoul(sep + 1, &end, 10);
    if (errno || *end || !line || line > 4294967295UL)
      return 0;
  }
  for (i = 1; i < size; i++) {
    Location *l = locations + i;
    if (!l->file)
      continue;
    if (sep) {
      const char *base = strrchr(l->file, '/');
      size_t n = (size_t)(sep - name);
      base = base ? base + 1 : l->file;
      if (l->line != line ||
          !((strlen(base) == n && !strncmp(name, base, n)) ||
            (strlen(l->file) == n && !strncmp(name, l->file, n))))
        continue;
      if (found && !strcmp(l->file, locations[found].file) &&
          l->unit == locations[found].unit)
        continue;
    } else if (i != l->entry || !l->function || strcmp(name, l->function))
      continue;
    if (found) {
      fputs("ambiguous source location\n", stderr);
      return 0;
    }
    found = i;
  }
  if (found)
    *pc = found;
  return found != 0;
}
