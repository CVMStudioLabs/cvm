int main(void) {
  signed char a = -4;
  short b = -1234;
  unsigned int c = 0xffffffffU;
  return (a * b / 7) + (b % 7) + (c >> 29) + (b >> 4) + (a < b);
}
