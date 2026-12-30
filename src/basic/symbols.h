/** @file Private BASIC symbols routines. */
enum { INTEGER, STRING, FIXED, REAL };
static int dimensions[LIMIT], extent[LIMIT][4];
static unsigned char types[MAX_REGS];
static int kinds[LIMIT], offsets[LIMIT];
static int strict, constant[LIMIT];
static int homes[LIMIT]; /* Persistent integer register, or -1 for frame storage. */
static int slots[LIMIT], ids[LIMIT], next_id;
static int slot(char *name) {
  int i;
  for (i = 0; i < variables; ++i)
    if (!strcmp(names[i], name))
      return i;
  return -1;
}
/** Suggest one missing, extra or mistyped character. */
static int near_name(const char *a, const char *b) {
  while (*a && *a == *b) {
    ++a;
    ++b;
  }
  return (*a && !strcmp(a + 1, b)) || (*b && !strcmp(a, b + 1)) ||
         (*a && *b && !strcmp(a + 1, b + 1));
}
static void undefined_name(const char *name) {
  char message[192];
  int i;
  sprintf(message, "undefined variable '%s'", name);
  for (i = 0; i < variables; i++)
    if (near_name(name, names[i])) {
      sprintf(message + strlen(message), ". Did you mean '%s'?", names[i]);
      break;
    }
  fail(message);
}
static void bind_name(char *name, int reg, int parameter) {
  int i = slot(name);
  if (i < 0) {
    if (variables == LIMIT)
      fail("too many variables");
    i = variables++;
    homes[i] = -1;
    ids[i] = 0;
    constant[i] = 0;
    dimensions[i] = 0;
    kinds[i] = offsets[i] = 0;
    strcpy(names[i], name);
  } else if (parameter)
    fail("duplicate parameter");
  slots[i] = reg;
}
/** Remember forward calls as well as definitions. */
typedef struct {
  char name[64];
  int count, defined;
} Signature;
static Signature routines[256];
static int routine_count, automatic, sub, globals;
static char global_names[LIMIT][64];
static int global_index(const char *name) {
  int i;
  for (i = 0; i < globals; i++)
    if (!strcmp(name, global_names[i]))
      return i;
  return -1;
}
static void signature(const char *name, int count, int definition) {
  int i;
  for (i = 0; i < routine_count; i++)
    if (!strcmp(routines[i].name, name))
      break;
  if (i == routine_count) {
    if (i == 256)
      fail("too many routines");
    ++routine_count;
    strcpy(routines[i].name, name);
    routines[i].count = count;
  }
  if (routines[i].count != count)
    fail("wrong argument count");
  if (definition && routines[i].defined)
    fail("duplicate routine");
  if (definition)
    routines[i].defined = 1;
}
