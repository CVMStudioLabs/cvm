/** @file
 * @brief Hosted file service. Guest handles index a per-run table.
 */
static const char *guest_string(const Cvm *vm, Word offset) {
  const char *p;
  if (!offset || offset >= vm->memory_size)
    return NULL;
  p = (const char *)vm->memory + offset;
  return memchr(p, 0, vm->memory_size - offset) ? p : NULL;
}

void hosted_close(Sim *s) {
  int i;
  for (i = 3; i < CVM_STREAM_COUNT; i++) {
    if (s->files[i])
      fclose(s->files[i]);
    s->files[i] = NULL;
  }
}

static int valid_mode(const char *mode) {
  if (!mode || !*mode || !strchr("rwa", *mode))
    return 0;
  mode++;
  return !*mode || !strcmp(mode, "b") || !strcmp(mode, "+") ||
         !strcmp(mode, "+b") || !strcmp(mode, "b+");
}

static Word stream_op(Sim *s, Word op, Word h, Word a, Word b) {
  const char *path, *other;
  FILE *file;
  long offset;
  int c;
  if (op == CVM_FLUSH && h == (Word)-1)
    return fflush(NULL);
  if (op == CVM_PUTC && h == 2)
    return fputc((unsigned char)a, stderr);
  if (op == CVM_FLUSH && (h == 1 || h == 2))
    return fflush(h == 1 ? stdout : stderr);
  if (!s->allow_files)
    return (Word)-1;
  if (op == CVM_REMOVE || op == CVM_RENAME) {
    path = guest_string(s->vm, a);
    if (!path || !*path)
      return (Word)-1;
    if (op == CVM_REMOVE)
      return remove(path);
    other = guest_string(s->vm, b);
    if (other && *other)
      return rename(path, other);
    return (Word)-1;
  }
  if (h < 3 || h >= CVM_STREAM_COUNT)
    return (Word)-1;
  file = s->files[h];
  if (op == CVM_OPEN || op == CVM_TEMP) {
    if (file)
      return (Word)-1;
    if (op == CVM_TEMP)
      file = tmpfile();
    else {
      path = guest_string(s->vm, a);
      other = guest_string(s->vm, b);
      if (!path || !*path || !valid_mode(other))
        return (Word)-1;
      file = fopen(path, other);
    }
    s->files[h] = file;
    s->busy[h] = 0;
    return file ? 0 : (Word)-1;
  }
  if (!file)
    return (Word)-1;
  if (op == CVM_BUFFER) {
    if (s->busy[h] || a > 2 || b > 65536 || (a && !b))
      return (Word)-1;
    s->busy[h] = 1;
    return setvbuf(file, NULL, a == 0 ? _IONBF : a == 1 ? _IOLBF : _IOFBF,
                   b ? b : BUFSIZ);
  }
  s->busy[h] = 1;
  switch (op) {
  case CVM_CLOSE:
    s->files[h] = NULL;
    return fclose(file);
  case CVM_FLUSH:
    return fflush(file);
  case CVM_GETC:
    c = fgetc(file);
    if (c == EOF)
      return ferror(file) ? (Word)-2 : (Word)-1;
    return (Word)c;
  case CVM_PUTC:
    return fputc((unsigned char)a, file);
  case CVM_TELL:
    offset = ftell(file);
    return offset < 0 || offset > 2147483647L ? (Word)-1 : (Word)offset;
  case CVM_SEEK:
    if (b > 2)
      return (Word)-1;
    offset = a > 2147483647u ? -1L - (long)~a : (long)a;
    return fseek(file, offset, b == 0 ? SEEK_SET : b == 1 ? SEEK_CUR : SEEK_END);
  case CVM_CLEAR:
    clearerr(file);
    return 0;
  }
  return (Word)-1;
}

static int stream_call(void *context, const Word *args, Word *result) {
  /* Sim embeds CvmHal as its first member. */
  *result = stream_op((Sim *)context, args[0], args[1], args[2], args[3]);
  return 0;
}
