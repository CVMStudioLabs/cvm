struct point {
  float x;
  double y;
};
static struct point points[] = {{1.5f, -2.5}, {2, 3.25}};
int main(void) {
  struct point p = points[0];
  double *q = &points[1].y;
  *q += p.x;
  return sizeof p != 12 || p.y != -2.5 || *q != 4.75;
}
