/** @file Exercise structure assignment with a changing 1 KiB payload. */
struct block {
  unsigned int words[256];
};

/** Copy a block and read back the updated word through the destination. */
int main(void) {
  static struct block source;
  struct block destination;
  unsigned int i, total = 0;
  for (i = 0; i < 20000; ++i) {
    source.words[i & 255] = i;
    destination = source;
    total += destination.words[i & 255];
  }
  return total;
}
