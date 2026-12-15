#ifndef CVM_SCREEN_H
#define CVM_SCREEN_H
#include "source.h"
#include <stdio.h>
#define SCREEN_ROWS 12
#define SCREEN_COLS 78
typedef struct {
  char rows[SCREEN_ROWS][SCREEN_COLS + 1];
  int current;
} Screen;
void screen_build(Screen *screen, Word pc, Word frame, Word count,
                  const unsigned char *breaks, const char *status);
void screen_render(const Screen *screen, FILE *output, int ansi);
#endif
