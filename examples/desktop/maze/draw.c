/** @file draw.c
 *  @brief Render the maze as rows in the desktop console.
 */
#include <stdio.h>
#include "maze.h"

/**
 * @brief Print the board, including any path marked by the solver.
 * @param map Row-major array of CELLS characters.
 */
void draw(const char *map) {
  int i;

  for (i = 0; i < CELLS; ++i) {
    putchar(map[i]);
    if ((i + 1) % WIDTH == 0)
      putchar('\n');
  }
}
