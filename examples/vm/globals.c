#include <stdio.h>

typedef struct {
  short a;
  char *name;
} Item;
Item items[] = {{-7, "apple"}, {8, "banana"}};
Item *p = items + 1;
int main(void) {
  puts(p->name + 1);
  return p->a + items[0].a;
}
