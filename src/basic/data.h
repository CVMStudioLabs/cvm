/** @file Object literals and typed frame storage. */
static int text_count;
static unsigned char texts[512][256];
/** Give literals private relocatable symbols, never format user data. */
static int literal(const char *text) {
  char label[32];
  int r;
  if (text_count == 512)
    fail("too many string literals");
  sprintf(label, ".text%d", text_count);
  strcpy((char *)texts[text_count++], text);
  r = address_of(label, 0);
  types[r] = STRING;
  return r;
}
static void write_text(void) {
  int i, j;
  for (i = 0; i < text_count; i++) {
    printf("D .text%d %d\n", i, (int)strlen((char *)texts[i]) + 1);
    for (j = 0; texts[i][j]; j++)
      printf("B %d %d\n", j, texts[i][j]);
  }
}
static int quoted(void) {
  char buf[256];
  int i = 0;
  for (;;) {
    if (!*cursor)
      fail("unterminated string");
    if (*cursor == '"') {
      ++cursor;
      if (*cursor != '"')
        break;
    }
    if (i == 255)
      fail("string exceeds 255 bytes");
    buf[i++] = *cursor++;
  }
  buf[i] = 0;
  return literal(buf);
}
static int typed(int r, int type) {
  types[r] = type;
  return r;
}
static int join(int a, int b) {
  int args[3];
  args[0] = result(LOCAL, reserve(256), 0);
  args[1] = a;
  args[2] = b;
  return typed(call("cvm_b_join", 0, args, 3), STRING);
}
