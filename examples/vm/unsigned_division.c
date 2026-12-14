int main(void) {
  unsigned int n = 0xffffffffU;
  return n / 10U != 429496729U || n % 10U != 5U;
}
