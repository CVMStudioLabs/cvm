int x = 20;
int *p = &x;
x++;
int twice(int n) {
    return n * 2;
}
twice(*p)
x
