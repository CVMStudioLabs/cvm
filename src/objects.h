#ifndef CVM_OBJECTS_H
#define CVM_OBJECTS_H
/* The linker keeps one text record per line. D records begin data sections.
   The label immediately preceding ENTER begins a function section. */
typedef struct Input Input;
typedef struct Section Section;
typedef struct Line Line;
struct Line {
  char *text;
  Section *section;
  Line *next;
};
struct Section {
  char *name;
  Input *owner;
  int live;
  Section *next;
};
struct Input {
  int extended, selected;
  Line *lines;
  Input *next;
};
static Input *inputs, **append_input = &inputs;
static Section *sections, **append_section = &sections;
static int collect;

static int function_label(Line *line) {
  do {
    line = line->next;
  } while (line && !strncmp(line->text, "G ", 2));
  return line && !strncmp(line->text, "I 0 ", 4);
}

static void index_sections(Input *obj) {
  Line *line;
  Section *section = NULL;
  char name[LEN];
  for (line = obj->lines; line; line = line->next) {
    char *s = line->text;
    if ((*s == 'D' || (*s == 'L' && function_label(line))) &&
        sscanf(s + 1, "%511s", name) == 1) {
      section = alloc_zero(sizeof *section);
      section->owner = obj;
      section->name = dupstr(name);
      *append_section = section;
      append_section = &section->next;
    }
    /* Type records have object scope even if emitted beside dead data. */
    if (strncmp(s, "G T ", 4) && strncmp(s, "G M ", 4))
      line->section = section;
  }
}

static void read_objects(char *path) {
  FILE *f = fopen(path, "r");
  Input *obj = NULL;
  Line **end = NULL;
  int archive = 0;
  char buf[8192];
  if (!f)
    error(path);
  line_no = 0;
  while (fgets(buf, sizeof buf, f)) {
    ++line_no;
    if (line_no == 1 && EQS(buf, "CVA1\n")) {
      archive = 1;
      continue;
    }
    if (EQS(buf, "CVO1\n") || EQS(buf, "CVO2\n")) {
      if (obj && !archive)
        error("unexpected object header");
      if (obj)
        index_sections(obj);
      obj = alloc_zero(sizeof *obj);
      obj->extended = EQS(buf, "CVO2\n");
      obj->selected = !archive;
      *append_input = obj;
      append_input = &obj->next;
      end = &obj->lines;
    } else {
      if (!obj)
        error("bad object header");
      *end = alloc_zero(sizeof **end);
      (*end)->text = dupstr(buf);
      end = &(*end)->next;
    }
  }
  if (ferror(f))
    error(path);
  fclose(f);
  if (!obj)
    error("missing object header");
  index_sections(obj);
}

static int activate(Input *from, const char *name) {
  Section *s, *candidate = NULL;
  if (EQS(name, "-"))
    return 0;
  for (s = sections; s; s = s->next) {
    if (!EQS(name, s->name) || (*name == '.' && s->owner != from))
      continue;
    if (s->owner->selected) {
      candidate = s;
      break;
    }
    if (!candidate)
      candidate = s;
  }
  if (!candidate || candidate->live)
    return 0;
  candidate->owner->selected = 1;
  candidate->live = 1;
  return 1;
}

/* Resolve transitive member dependencies until no further symbols are
   requested. Internal control-flow labels stay in their parent function. */
static char *entry_name = "main";
static void select_objects(void) {
  int changed;
  Input *obj;
  activate(NULL, "main");
  do {
    Section *section;
    changed = 0;
    /* Only a selected startup unit (atexit) wraps the main call. */
    for (section = sections; section; section = section->next)
      if (section->owner->selected && EQS(section->name, "__cvm_start")) {
        entry_name = "__cvm_start";
        changed |= activate(NULL, entry_name);
      }
    for (obj = inputs; obj; obj = obj->next) {
      Line *line;
      if (!obj->selected)
        continue;
      for (line = obj->lines; line; line = line->next) {
        char name[LEN], *s = line->text;
        char storage;
        if (collect && line->section && !line->section->live)
          continue;
        if ((*s == 'I' && sscanf(s, "I %*s %*s %*s %*s %511s", name) == 1) ||
            (*s == 'W' && sscanf(s, "W %*s %*s %511s", name) == 1) ||
            (!strncmp(s, "G D ", 4) && line->section &&
             line->section->name[0] &&
             sscanf(s, "G D %511s %c", name, &storage) == 2 && storage == 'b'))
          changed |= activate(obj, name);
      }
    }
  } while (changed);
}
#endif
