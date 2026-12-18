/** @file maze.h
 *  @brief Dimensions and operations for a row-major maze.
 */
#ifndef MAZE_H
#define MAZE_H

/** Cells in one row. */
#define WIDTH 15
/** Number of rows. */
#define HEIGHT 7
/** Maximum queue length. */
#define CELLS (WIDTH * HEIGHT)

int solve(char *map);
void draw(const char *map);

#endif
