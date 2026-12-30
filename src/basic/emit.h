/** @file Private BASIC emit routines. */
static int last_line;
static Record *emit(int op, int a, Word b, Word c, const char *label, int col) {
  Record *r = calloc(1, sizeof *r);
  if (!r)
    fail("out of memory");
  *tail = r;
  tail = &r->next;
  r->op = op;
  r->a = a;
  r->b = b;
  r->c = c;
  r->file = path;
  r->line = row;
  if (op != LABEL && op != DEBUG_RECORD)
    last_line = row;
  if (col && sites) {
    r->path = path;
    r->row = row;
    r->column = col;
  }
  r->label = "-";
  if (label) {
    r->label = malloc(strlen(label) + 1);
    if (!r->label)
      fail("out of memory");
    strcpy(r->label, label);
  }
  return r;
}
static int new_register(void) {
  if ((unsigned)registers >= MAX_REGS)
    fail("function too large");
  types[registers] = INTEGER;
  return registers++;
}
static int result(int op, Word b, Word c) {
  int reg = new_register();
  emit(op, reg, b, c, NULL, 0);
  return reg;
}
static int reserve(int size) {
  if (entry->c < 8)
    entry->c = 8;
  entry->c += size;
  return (int)entry->c;
}
/** Snapshot a read so loop bounds and SELECT values survive later assignments. */
static int read_local(int index) {
  if (homes[index] >= 0)
    return result(MOV, homes[index], 0);
  return result(LOAD, result(LOCAL, offsets[index], 0), 4);
}

/** Commit an assignment after the right side has been fully evaluated.
 * Only promote an unconditional first binding. A declaration inside a
 * branch or a skipped loop must retain the original frame semantics.
 */
static void expose(int index, int parameter) {
  char record[128];
  int offset, address;
  if (level == 2 && !dimensions[index] && kinds[index] == INTEGER &&
      !offsets[index] && (!depth || homes[index] >= 0)) {
    if (homes[index] >= 0)
      emit(MOV, homes[index], slots[index], 0, NULL, 0);
    else if (parameter)
      homes[index] = slots[index];
    else
      homes[index] = result(MOV, slots[index], 0);
    return;
  }
  if (!offsets[index])
    offsets[index] = reserve(4);
  offset = offsets[index];
  if (debug && !ids[index]) {
    static int next_type = 4;
    int j, type = kinds[index] + 1, size = 4;
    for (j = dimensions[index] - 1; j >= 0; j--) {
      size *= extent[index][j];
      sprintf(record, "T %d a %d 0 %d", ++next_type, size, type);
      type = next_type;
      emit(DEBUG_RECORD, 0, 0, 0, record, 0);
    }
    ids[index] = ++next_id;
    sprintf(record, "V %d %c %d %d %s", offset, parameter ? 'p' : 'l', type,
            ids[index], names[index]);
    emit(DEBUG_RECORD, 0, 0, 0, record, 0);
    if (parameter) {
      sprintf(record, "A %d %d", ids[index], index);
      emit(DEBUG_RECORD, 0, 0, 0, record, 0);
    }
  }
  if (entry->c < (Word)offset)
    entry->c = offset;
  if (dimensions[index])
    return;
  address = result(LOCAL, offset, 0);
  emit(STORE, slots[index], address, 4, NULL, 0);
}
static int address_of(const char *name, int col) {
  int reg = new_register();
  emit(IMM, reg, 0, 0, name, col);
  return reg;
}
/** Arguments are fully evaluated before staging any PUSH instructions.
 * Compact release code relocates the call itself, retaining its source
 * location. CALL1 stages one argument directly from its source register.
 */
static int call(char *name, int col, int *args, int count) {
  int i, reg, direct = compact && level == 2;
  reg = direct ? new_register() : address_of(name, col);
  if (direct && count == 1) {
    emit(CALL1, reg, 0, args[0], name, col);
    return reg;
  }
  for (i = 0; i < count; ++i)
    emit(PUSH, args[i], 0, 0, NULL, 0);
  if (!direct)
    return result(CALL, reg, 0);
  emit(CALLD, reg, 0, 0, name, col);
  return reg;
}
/** Keep BASIC signatures out of the guest image and debug map. */
static void arity_record(const char *name, int count, int col) {
  char info[4160];
  sprintf(info, "K %c %s %d %d %d %s", col ? 'C' : 'D', name, count, row, col,
          sites ? path : "-");
  emit(DEBUG_RECORD, 0, 0, 0, info, 0);
}
static int global_address(int i) {
  char buf[32];
  sprintf(buf, imported < 0 ? ".shared%d" : "__shared%d", i);
  return address_of(buf, 0);
}

static int serial;
/** Allocate a unique local destination within this object. */
static int label_id(void) { return ++serial; }
static Record *branch(int op, int r, int id) {
  char dest[32];
  sprintf(dest, ".basic%d", id);
  return emit(op, r, 0, 0, dest, 0);
}
static void mark(int id) { branch(LABEL, 0, id); }
