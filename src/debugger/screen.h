/** @file
 * @brief Build and render the debugger virtual screen.
 */
#ifndef CVM_SCREEN_H
#define CVM_SCREEN_H
#include "source.h"
#include "values.h"
#include <stdio.h>
#define SCREEN_ROWS 256
#define SCREEN_COLS 512
typedef struct {
  char rows[SCREEN_ROWS][SCREEN_COLS + 1];
  int current, height, width, divider, next;
} Screen;
void screen_build(Screen *screen, View *view, int ansi,
                  const unsigned char *breaks, const char *status);
void screen_render(const Screen *screen, FILE *output, int ansi);
void screen_note(Screen *screen, const char *text);
#endif
