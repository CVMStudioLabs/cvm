int main(void) {
  unsigned int u = 0xffffffffU;
  double d = u;
  int n = -2.99;
  if (d != 4294967295.0 || (unsigned)d != u)
    return 1;
  if (n != -2 || (float)n != -2.f || (int)-.99 != 0)
    return 2;
  return (double)0xDEAD != 57005.0 || (unsigned char)255.9 != 255;
}
