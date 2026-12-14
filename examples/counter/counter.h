#ifndef COUNTER_H
#define COUNTER_H
#define LIMIT 10
extern volatile unsigned int ticks;
void advance(void);
#endif
