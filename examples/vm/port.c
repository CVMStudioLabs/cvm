#define COUNT 5
typedef unsigned int U;
enum E { A = 2, B };
union Port {
  U value;
  unsigned char bytes[4];
};
static U run(register int n) {
  auto int i = 0;
  const int last = COUNT;
  volatile union Port p;
  p.value = 0;
  do {
    ++i;
    if (i == 1)
      continue;
    else
      p.value += i;
    if (i == last)
      break;
  } while (i < n);
  switch (p.bytes[0]) {
  case 14:
    goto ok;
  default:
    return 1;
  }
ok:
  return (B == 3 && 2 + 3 * 4 == 14 && (8 >> 1 + 1) == 2) ? 0 : 2;
}
int main(void) { return run(10); }
