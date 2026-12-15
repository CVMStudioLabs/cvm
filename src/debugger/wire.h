#ifndef CVM_WIRE_H
#define CVM_WIRE_H
#include "agent.h"
#define WIRE_VERSION 0x31474244UL
static int receive(CvmLink *l) {
  int c;
  if (l->failed)
    return -1;
  c = l->read(l->context);
  if (c < 0)
    l->failed = 1;
  return c;
}
static void send_byte(CvmLink *l, int c) {
  if (!l->failed && l->write(c & 255, l->context) < 0)
    l->failed = 1;
}
static void flush_link(CvmLink *l) {
  if (!l->failed && l->flush(l->context) < 0)
    l->failed = 1;
}
static void send_word(CvmLink *l, Word x) {
  int i;
  for (i = 0; i < 4; i++) {
    send_byte(l, (unsigned char)x);
    x >>= 8;
  }
}
static Word receive_word(CvmLink *l) {
  Word x = 0;
  int i;
  for (i = 0; i < 4; i++)
    x |= (Word)receive(l) << (8 * i);
  return x;
}
static Word fingerprint(const unsigned char *image, size_t length) {
  Word h = 2166136261UL;
  while (length--)
    h = (h ^ *image++) * (Word)16777619;
  return h;
}
#endif
