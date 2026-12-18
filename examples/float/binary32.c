int main(void) {
  float x = .5f;
  x += 2;
  if (x++ != 2.5F || --x != 2.5f)
    return 1;
  if (sizeof(x + 1) != 4 || sizeof(x + .5) != 8)
    return 2;
  return (x * 3 - 1) / 2 != 3.25f || 16777216.f + 1 != 16777216.f;
}
