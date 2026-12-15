#include <stddef.h>
static const char *entries[] = {"entry", NULL};
int main(void) { return entries[0][0] == 'e' && entries[1] == NULL; }
