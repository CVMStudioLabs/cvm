#include "counter.h"
volatile unsigned int ticks;
static unsigned int step = 2;

void advance(void) {
    ticks += step;
}
