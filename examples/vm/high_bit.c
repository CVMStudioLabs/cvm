int main(void) {
  unsigned int mask = 1U << 31;
  return (mask >> 31) != 1U;
}
