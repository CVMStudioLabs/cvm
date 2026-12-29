/** @file Stage one bounded image. Never write a slot until verification passes.
 */
#include "loader.h"
#include "checksum.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
static unsigned char memory[RAM];
static Word registers[REGISTERS];
static Frame frames[FRAMES];
Cvm vm = {memory, RAM,  registers, REGISTERS, frames,
          FRAMES, NULL, NULL,      NULL,      0};
#ifndef CVM_PICO2
Sim sim;
#define staging upload.image
#else
static unsigned char staging[LIMIT];
static Slot temporary;
#endif
const CvmHost *host;
Store store;
static Slot upload;
static Word used, expected;

Word fingerprint(const Slot *s) { return cvm_checksum(s->image, s->length); }
const char *prepare(CvmState *state, const Slot *s) {
  if (cvm_start_host(state, &vm, s->image, s->length, host) != CVM_READY)
    return state->error;
  return cvm_verify(state);
}
int number(const char *s, Word *out) {
  unsigned long n;
  if (!*s || s[strspn(s, "0123456789")])
    return 0;
  errno = 0;
  n = strtoul(s, NULL, 10);
  if (errno || (unsigned long)(Word)n != n)
    return 0;
  *out = (Word)n;
  return 1;
}
int unhex(const char *s, unsigned char *out, Word capacity) {
  const char *digits = "0123456789abcdefABCDEF";
  int n = 0;
  while (*s) {
    const char *a, *b;
    if (!s[1] || (Word)n >= capacity)
      return -1;
    a = strchr(digits, *s++);
    b = strchr(digits, *s++);
    if (!a || !b)
      return -1;
    out[n++] =
        (unsigned char)(((a - digits) % 16 + (a - digits >= 16 ? 10 : 0)) * 16 +
                        (b - digits) % 16 + (b - digits >= 16 ? 10 : 0));
  }
  return n;
}
/** The reserved name "-" selects verified volatile storage on the board. */
const Slot *lookup_image(const char *name) {
  int i = slot_number(&store, name);
#ifdef CVM_PICO2
  if (!strcmp(name, "-") && temporary.length)
    return &temporary;
#endif
  return i < 0 ? NULL : &store.slots[i];
}

/** Validate a volatile submission without writing any application slot. */
const char *load_cell(CvmState *state, Word prefix) {
  const char *error;
  if (!upload.length || used != upload.length)
    return "incomplete upload";
  if (expected != fingerprint(&upload))
    return "checksum mismatch";
  error = cvm_start_cell(state, &vm, upload.image, upload.length, host, prefix);
  if (!error)
    upload.length = 0;
  return error;
}

static const char *commit(int ram) {
  CvmState state;
  const char *error;
  if (!upload.length || used != upload.length)
    return "incomplete upload";
  if (expected != fingerprint(&upload))
    return "checksum mismatch";
  error = prepare(&state, &upload);
  if (error)
    return error;
#ifdef CVM_PICO2
  if (ram) {
    temporary = upload;
    strcpy(temporary.name, "-");
    upload.length = 0;
    return NULL;
  }
#else
  (void)ram;
#endif
  if (!slot_install(&store, upload.name, upload.image, used))
    return "no free slot or flash write failed";
  upload.length = 0;
  return NULL;
}
#ifndef CVM_PICO2
/** Receive 128-byte XMODEM-CRC blocks on a binary-clean terminal.
 * A repeated previous block means its acknowledgement was lost. */
static int reply(int c) { return putchar(c) != EOF && !fflush(stdout); }
static const char *receive(const char *name, Word length) {
  unsigned seq = 1, failures = 0;
  unsigned char block[132], previous[128];
  used = 0;
  if (!reply('C'))
    return "transfer unavailable";
  while (failures < 10) {
    int c = getchar();
    Word crc = 0, bytes;
    unsigned i, k;
    if (c == 4 && used == length) {
      const char *error;
      strcpy(upload.name, name);
      upload.length = length;
      expected = fingerprint(&upload);
      error = commit(0);
      upload.length = 0;
      reply(error ? 24 : 6);
      return error;
    }
    if (c != 1 || fread(block, 1, sizeof block, stdin) != sizeof block)
      break;
    for (i = 2; i < 130; i++) {
      crc ^= (Word)block[i] << 8;
      for (k = 0; k < 8; k++)
        crc = ((crc << 1) ^ ((crc & 32768) ? 0x1021 : 0)) & 65535;
    }
    if (block[0] + block[1] != 255 ||
        crc != ((Word)block[130] << 8 | block[131])) {
      if (!reply(21))
        break;
      failures++;
      continue;
    }
    if (block[0] == (seq & 255) && used < length) {
      bytes = length - used > 128 ? 128 : length - used;
      memcpy(previous, block + 2, 128);
      memcpy(upload.image + used, previous, bytes);
      used += bytes;
      seq++;
      failures = 0;
    } else if (!used || block[0] != ((seq - 1) & 255) ||
               memcmp(previous, block + 2, 128))
      break;
    if (!reply(6))
      break;
  }
  reply(24);
  return "incomplete XMODEM transfer";
}
#endif
void cancel_upload(void) {
  upload.length = 0;
#ifdef CVM_PICO2
  temporary.length = 0;
#endif
}
const char *transfer(int n, char **v) {
  Word offset, len, hash;
  unsigned char chunk[256];
  int count;
  if (n == 1 && !strcmp(v[0], "CANCEL")) {
    upload.length = 0;
    return NULL;
  }
#ifdef CVM_PICO2
  if (n == 1 && !strcmp(v[0], "STAGE"))
    return commit(1);
#endif
  if (n == 1 && !strcmp(v[0], "COMMIT"))
    return commit(0);
  if (n == 3 && !strcmp(v[0], "WRITE")) {
    if (!upload.length || !number(v[1], &offset) || offset != used)
      return "unexpected offset";
    count = unhex(v[2], chunk, sizeof chunk);
    if (count <= 0 || (Word)count > upload.length - used)
      return "invalid chunk";
    memcpy(staging + used, chunk, count);
    used += count;
    return NULL;
  }
  if (n == 2 && !strcmp(v[0], "VERIFY")) {
    CvmState state;
    const Slot *slot = lookup_image(v[1]);
    return slot ? prepare(&state, slot) : "unknown application";
  }
  if (n < 2 || !slot_valid(v[1]))
    return "invalid name or command";
  if (upload.length)
    return "cancel previous upload first";
  if (n == 4 && !strcmp(v[0], "BEGIN")) {
    if (!number(v[2], &len) || !len || len > LIMIT || !number(v[3], &hash))
      return "invalid size or checksum";
    strcpy(upload.name, v[1]);
    upload.length = len;
#ifdef CVM_PICO2
    temporary.length = 0;
    upload.image = staging;
#endif
    expected = hash;
    used = 0;
    return NULL;
  }
#ifndef CVM_PICO2
  if (n == 3 && !strcmp(v[0], "XMODEM") && number(v[2], &len) && len &&
      len <= LIMIT)
    return receive(v[1], len);
  if (n == 3 && !strcmp(v[0], "LOAD")) {
    const char *error;
    FILE *f = fopen(v[2], "rb");
    if (!f)
      return "cannot open image";
    used = (Word)fread(upload.image, 1, LIMIT, f);
    if (getc(f) != EOF || !used || ferror(f)) {
      fclose(f);
      return "empty, unreadable or oversized image";
    }
    fclose(f);
    strcpy(upload.name, v[1]);
    upload.length = used;
    expected = fingerprint(&upload);
    error = commit(0);
    upload.length = 0;
    return error;
  }
#endif
  return "unknown command or arguments";
}
