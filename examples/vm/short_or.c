int main(void) {
  int hits = 0;
  if (1 || ++hits)
    return hits;
  return 1;
}
