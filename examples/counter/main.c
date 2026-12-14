#include "counter.h"
#include "counter.h"
#include <stdio.h>

static unsigned int step = 5;

int main(void) {
    unsigned int i;
    for (i = 0; i < step; ++i)
        advance();
    if (ticks != LIMIT)
        return 1;
    puts("counter ok");
    return 0;
}
