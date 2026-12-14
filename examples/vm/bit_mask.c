int main(void) {
  unsigned int flags = 0x81U;
  flags &= ~1U;
  flags |= 4U;
  flags ^= 0x80U;
  return flags;
}
