static unsigned int step(unsigned int x) {
  return x * 1664525U + 1013904223U;
}
int main(void) { return step(1) != 1015568748U; }
