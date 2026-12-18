/** @file main.c
 *  @brief Find a shortest route through an editable ASCII maze.
 */
#include <stdio.h>
#include <string.h>
#include "maze.h"

/** Keep one string per row so each width can be checked separately. */
static const char *rows[] = {
  "###############",
  "#S    #       #",
  "### # # ##### #",
  "#   #   #     #",
  "# ##### # ### #",
  "#       #   E #",
  "###############"
};

/**
 * @brief Check the board size, solve it and display the result.
 * @return Zero for a solution, one for no route, two for invalid input.
 */
int main(void) {
  char maze[CELLS];
  int row;
  int steps;

  if (sizeof rows / sizeof rows[0] != HEIGHT) {
    puts("Check the map dimensions.");
    return 2;
  }
  for (row = 0; row < HEIGHT; ++row) {
    if (strlen(rows[row]) != WIDTH) {
      printf("Check the width of row %d.\n", row + 1);
      return 2;
    }
    memcpy(maze + row * WIDTH, rows[row], WIDTH);
  }
  steps = solve(maze);
  draw(maze);
  if (steps == -2) {
    puts("Use one S, one E, spaces and # walls.");
    return 2;
  }
  if (steps == -1) {
    puts("No route.");
    return 1;
  }
  printf("Shortest route: %d steps\n", steps);
  return 0;
}
