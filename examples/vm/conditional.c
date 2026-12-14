int main(void) {
  int count = 2;
  int value = count ? ++count : --count;
  return value * 10 + count;
}
