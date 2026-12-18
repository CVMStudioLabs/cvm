/** @file solve.c
 *  @brief Breadth-first search with one predecessor per visited cell.
 */
#include "maze.h"

/** The pending queue occupies indices head through tail minus one. */
typedef struct {
  int queue[CELLS];       /**< Cell indices in discovery order. */
  int parent[CELLS];      /**< Predecessor, or -1 before discovery. */
  int head;               /**< Next cell to explore. */
  int tail;               /**< Next free queue slot. */
} Search;

/**
 * @brief Enqueue a reachable neighbor on its first visit.
 * @param[in,out] search Queue and predecessor links.
 * @param map Board containing walls marked with '#'.
 * @param from Cell from which the neighbor was reached.
 * @param next In-bounds neighbor index.
 */
static void visit(Search *search, const char *map, int from, int next) {
  if (map[next] == '#' || search->parent[next] != -1)
    return;

  /* Mark on insertion so even a loop cannot enqueue a cell twice. */
  search->parent[next] = from;
  search->queue[search->tail] = next;
  ++search->tail;
}

/**
 * @brief Trace the shortest route from the exit back to the start.
 * @param[in,out] map Board on which intermediate steps become dots.
 * @param search Completed predecessor links, with the start its own parent.
 * @param cell Exit index.
 * @return Number of moves, including the final move onto the exit.
 */
static int trace_route(char *map, const Search *search, int cell) {
  int steps = 0;

  while (search->parent[cell] != cell) {
    cell = search->parent[cell];
    if (map[cell] == ' ')
      map[cell] = '.';
    ++steps;
  }
  return steps;
}

/**
 * @brief Explore cells in increasing distance from the start.
 * @param[in,out] map Array of CELLS characters, with one start S and one exit E.
 * @return Shortest distance, -1 if unreachable, or -2 for an invalid board.
 */
int solve(char *map) {
  Search search;
  int start = -1;
  int goal = -1;
  int cell;

  for (cell = 0; cell < CELLS; ++cell) {
    search.parent[cell] = -1;
    if (map[cell] == 'S' && start == -1)
      start = cell;
    else if (map[cell] == 'E' && goal == -1)
      goal = cell;
    else if (map[cell] != ' ' && map[cell] != '#')
      return -2;
  }
  if (start == -1 || goal == -1)
    return -2;

  search.head = 0;
  search.tail = 1;
  search.queue[0] = start;
  search.parent[start] = start;
  while (search.head < search.tail) {
    cell = search.queue[search.head];
    ++search.head;
    if (cell == goal)
      return trace_route(map, &search, goal);

    if (cell % WIDTH > 0)
      visit(&search, map, cell, cell - 1);
    if (cell % WIDTH < WIDTH - 1)
      visit(&search, map, cell, cell + 1);
    if (cell >= WIDTH)
      visit(&search, map, cell, cell - WIDTH);
    if (cell < CELLS - WIDTH)
      visit(&search, map, cell, cell + WIDTH);
  }
  return -1;
}
