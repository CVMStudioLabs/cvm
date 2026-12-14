int main(void) {
  short samples[4] = {3, 7, 11, 15};
  short *p = samples + 3;
  --p;
  return *p + (p - samples);
}
