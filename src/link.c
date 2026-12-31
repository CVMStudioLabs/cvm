/** @file
 * @brief Resolve object symbols and write a linked guest image.
 */
#include "common.h"
#include "cvm.h"
#include "isa.h"
#include "objects.h"
#include "tool_version.h"
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
typedef struct Symbol Symbol;
struct Symbol {
  char *name;
  Site *definition;
  int unit, code, basic_arity;
  Word addr;
  Symbol *next;
};
static FILE *map, *listing;
static Word hash = 2166136261UL;
static void output(unsigned char byte) {
  if (map)
    hash = (hash ^ byte) * (Word)16777619;
  putchar(byte);
}
static Symbol *symbols;
static int unit, compact = 1;
static Word *table, wide, capacity;
static Word pc, used;
static unsigned char data[MEMORY];
/** Print source coordinates only when the object supplied a binding site. */
static void prefix(Site *site, const char *severity) {
  if (site)
    fprintf(stderr, "%s:%d:%d: %s: ", site->file, site->row, site->column,
            severity);
}

static void previous(Symbol *symbol) {
  if (symbol->definition) {
    prefix(symbol->definition, "note");
    fprintf(stderr, "previous definition of %s\n", symbol->name);
  }
}

static void located_error(Site *site, const char *message) {
  if (!site)
    error(message);
  prefix(site, "error");
  fprintf(stderr, "%s\n", message);
  exit(1);
}

static Symbol *find(const char *name, int define, int code, Site *site) {
  Symbol *p;
  int scope = name[0] == '.' ? unit : 0;
  for (p = symbols; p; p = p->next)
    if (p->unit == scope && EQS(name, p->name)) {
      if (define) {
        prefix(site, "error");
        fprintf(stderr, "duplicate symbol: %s", name);
        if (!site)
          fprintf(stderr, " (object line %d)", line_no);
        if (EQS(name, "main"))
          fputs(". Keep one entry point.", stderr);
        fputc('\n', stderr);
        previous(p);
        exit(1);
      }
      return p;
    }
  if (!define) {
    prefix(site, "error");
    fprintf(stderr, "undefined symbol: %s", name);
    if (!site && !EQS(name, entry_name))
      fprintf(stderr, " (object line %d)", line_no);
    if (EQS(name, "main"))
      fputs(". Add a C source defining main.", stderr);
    else
      fputs(". Check sources and libraries.", stderr);
    fputc('\n', stderr);
    exit(1);
  }
  p = alloc_zero(sizeof *p);
  p->name = dupstr(name);
  p->definition = site;
  p->unit = scope;
  p->addr = code ? pc : used;
  p->code = code;
  p->next = symbols;
  symbols = p;
  return p;
}
static void word(Word w) {
  int i;
  for (i = 0; i < 4; i++) {
    output((unsigned char)w);
    w >>= 8;
  }
}
/* Instruction addresses are indices in both formats. Only oversized
   operands need storage outside the four-byte CVM2 instruction stream. */
static void instruction(Word op, Word a, Word b, Word c) {
  if (!compact) {
    word(op);
    word(a);
    word(b);
    word(c);
  } else if ((a | b | c) <= 255) {
    word(op | (a << 8) | (b << 16) | (c << 24));
  } else {
    if (wide >= capacity)
      error("object changed during link");
    word(op | WIDE | (wide << 8));
    table[3 * wide] = a;
    table[3 * wide + 1] = b;
    table[3 * wide + 2] = c;
    wide++;
  }
}
static Word number(char *s) {
  char *end;
  unsigned long n = strtoul(s, &end, 10);
  if (!*s || *end || n > 4294967295UL)
    error("bad object number");
  return (Word)n;
}
static void process(Input *obj, int pass) {
  Line *line;
  char name[LEN], arg[LEN], extra;
  unsigned long a, b, c, op;
  Word start = 0, len = 0, off;
  Symbol *sym;
  int extended = obj->extended;
  if (extended && !compact)
    error("CVO2 requires CVM2");
  line_no = 1;
  for (line = obj->lines; line; line = line->next) {
    char *buf = line->text;
    ++line_no;
    if (collect && line->section && !line->section->live)
      continue;
    /* Zero means a C or legacy definition with no BASIC signature. */
    if (!strncmp(buf, "G K ", 4)) {
      char kind;
      int count, pos = 0;
      Site site;
      if (sscanf(buf + 4, "%c %63s %d %d %d %n", &kind, name, &count, &site.row,
                 &site.column, &pos) != 5 ||
          !pos || count < 0 || count > 128 || !strchr("DC", kind))
        error("invalid BASIC signature");
      if (!pass && kind == 'D')
        find(name, 0, 0, line->site)->basic_arity = count + 1;
      if (pass == 1 && kind == 'C') {
        char file[4096], msg[190];
        Site *where = NULL;
        if (sscanf(buf + 4 + pos, "%4095[^\n]", file) == 1 &&
            strcmp(file, "-")) {
          site.file = file;
          where = &site;
        }
        sym = find(name, 0, 0, where);
        if (sym->basic_arity && sym->basic_arity != count + 1) {
          sprintf(msg, "%.63s expects %d argument(s), received %d", name,
                  sym->basic_arity - 1, count);
          located_error(where, msg);
        }
      }
      continue;
    }
    if (!strncmp(buf, "G P ", 4))
      continue;
    if (!strncmp(buf, "G ", 2)) {
      if (!strchr(buf, '\n'))
        error("unterminated debug record");
      if (pass == 2 && map && !strncmp(buf, "G D ", 4)) {
        int pos;
        if (sscanf(buf + 4, "%511s %n", name, &pos) != 1)
          error("invalid debug object");
        fprintf(map, "%lu %d V %lu %s", (unsigned long)pc, unit,
                (unsigned long)find(name, 0, 0, line->site)->addr,
                buf + 4 + pos);
      } else if (pass == 2 && map)
        fprintf(map, "%lu %d %s", (unsigned long)pc, unit, buf + 2);
    } else if (*buf == 'L' && sscanf(buf, "L %511s %c", name, &extra) == 1) {
      if (!pass)
        find(name, 1, 1, line->site);
    } else if (*buf == 'D' &&
               sscanf(buf, "D %511s %511s %c", name, arg, &extra) == 2) {
      len = number(arg);
      start = used;
      if (!len || len > MEMORY - used)
        located_error(line->site, "data overflow");
      if (!pass)
        find(name, 1, 0, line->site);
      used = (used + len + 3) & ~3u;
    } else if (*buf == 'B' &&
               sscanf(buf, "B %lu %lu %c", &a, &b, &extra) == 2) {
      if (a >= len || b > 255)
        error("bad data byte");
      if (!pass)
        data[start + a] = (unsigned char)b;
    } else if (*buf == 'W' &&
               sscanf(buf, "W %lu %lu %511s %c", &a, &b, name, &extra) == 3) {
      int i;
      if (a > len || len - a < 4)
        error("invalid data relocation");
      if (pass == 1) {
        off = find(name, 0, 0, line->site)->addr + (Word)b;
        for (i = 0; i < 4; i++) {
          data[start + a + i] = (unsigned char)off;
          off >>= 8;
        }
      }
    } else if (*buf == 'I' && sscanf(buf, "I %lu %lu %lu %lu %511s %c", &op, &a,
                                     &b, &c, name, &extra) == 5) {
      if (pc >= MAX_CODE || op > (extended ? LAST_OPCODE : PUTS) ||
          a > 4294967295UL || b > 4294967295UL || c > 4294967295UL)
        error("bad instruction");
      pc++;
      if (pass == 2) {
        if (!EQS(name, "-")) {
          sym = find(name, 0, 0, line->site);
          off = sym->addr;
          if (op == JMP || op == JNZ || (op >= JZ && op <= CALL1)) {
            if (!sym->code)
              located_error(line->site, "branch to data");
          } else if (op != IMM)
            error("bad relocation");
          if (op == JMP)
            a = off;
          else
            b = off;
        }
        instruction((Word)op, (Word)a, (Word)b, (Word)c);
      }
    } else
      error("bad object record");
  }
}

static void write_listing(void) {
  Symbol *sym;
  fprintf(listing, "instructions %lu\ninitial_ram_bytes %lu\n",
          (unsigned long)pc, (unsigned long)used);
  for (sym = symbols; sym; sym = sym->next)
    fprintf(listing, "%s %lu %s unit %d\n", sym->code ? "code" : "data",
            (unsigned long)sym->addr, sym->name, sym->unit);
  if (ferror(listing) || fclose(listing))
    error("cannot write link map");
}

/** Freeze the selected members in layout order. The next link appends
 * a cell after this prefix, including any newly needed archive members. */
static void save_session(const char *path) {
  Input *obj;
  Line *line;
  FILE *f = fopen(path, "w");
  if (!f)
    error("cannot create session object");
  fputs("CVR1\n", f);
  for (obj = inputs; obj; obj = obj->next)
    if (obj->selected) {
      fputs(obj->extended ? "CVO2\n" : "CVO1\n", f);
      for (line = obj->lines; line; line = line->next) {
        Line *bound = !strncmp(line->text, "G P ", 4) ? line->next : line;
        if (collect && bound->section && !bound->section->live)
          continue;
        fputs(line->text, f);
        /* bind_site terminates the path in place. */
        if (!strchr(line->text, '\n'))
          fputc('\n', f);
      }
    }
  if (ferror(f) || fclose(f))
    error("cannot write session object");
}

int main(int argc, char **argv) {
  const char *session = NULL, *trigger = NULL, *wrapper = NULL;
  int pass;
  Symbol *main_sym;
  Word i;
  if (version_requested(argc, argv))
    return 0;
#ifdef _WIN32
  /* The image is arbitrary bytes. Never expand LF to CRLF. */
  if (_setmode(_fileno(stdout), _O_BINARY) == -1)
    error("cannot switch image output to binary mode");
#endif
  if (argc > 1 && (EQS(argv[1], "-mcvm1") || EQS(argv[1], "-mcvm2"))) {
    compact = EQS(argv[1], "-mcvm2");
    argc--;
    argv++;
  }
  if (argc > 1 && EQS(argv[1], "--gc-sections")) {
    collect = 1;
    argv++;
    argc--;
  }
  if (argc >= 5 && EQS(argv[1], "--wrap-if-used")) {
    trigger = argv[2];
    wrapper = argv[3];
    argv += 3;
    argc -= 3;
  }
  if (argc >= 5 && EQS(argv[1], "--session")) {
    if (!compact || EQS(argv[2], "main"))
      error("sessions require CVM2 and a unique entry");
    entry_name = argv[2];
    session = argv[3];
    argc -= 3;
    argv += 3;
  }
  if (argc >= 4 && EQS(argv[1], "-Map")) {
    listing = fopen(argv[2], "w");
    if (!listing)
      error("cannot create link map");
    argv += 2;
    argc -= 2;
  }
  if (argc >= 4 && EQS(argv[1], "-g")) {
    map = fopen(argv[2], "w");
    if (!map)
      error("cannot create debug map");
    fputs("CVMD1\n", map);
    argc -= 2;
    argv += 2;
  }
  if (argc < 2)
    error("usage: cvmld [-mcvm1|-mcvm2] file.cvo ...");
  for (unit = 1; unit < argc; unit++)
    read_objects(argv[unit]);
  select_objects(trigger, wrapper);
  for (pass = 0; pass < 3; pass++) {
    Input *obj;
    pc = 1;
    used = 16;
    unit = 0;
    for (obj = inputs; obj; obj = obj->next)
      if (obj->selected) {
        ++unit;
        process(obj, pass);
      }
    if (pass == 1) {
      main_sym = find(entry_name, 0, 0, NULL);
      if (!main_sym->code)
        located_error(main_sym->definition, "main is not code");
      for (i = 0; i < 4; ++i)
        output((compact ? COMPACT_MAGIC : MAGIC)[i]);
      word(main_sym->addr);
      word(used);
      word(pc);
      for (i = 0; i < used; ++i)
        output(data[i]);
      capacity = pc;
      if (compact)
        table = alloc_zero(3 * capacity * sizeof *table);
      instruction(JMP, 0, 0, 0);
    }
  }
  if (compact) {
    for (i = 0; i < wide * 3; i++)
      word(table[i]);
    word(wide);
    free(table);
  }
  if (map) {
    fprintf(map, "END %lu %08lx\n", (unsigned long)pc, (unsigned long)hash);
    if (ferror(map) || fclose(map))
      error("cannot write debug map");
  }
  if (listing)
    write_listing();
  if (session && !ferror(stdout))
    save_session(session);
  return ferror(stdout) != 0;
}
