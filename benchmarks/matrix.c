/** @file Row-major updates to a 16 by 16 matrix. */

/** Return the sum of all updated values over 500 passes. */
int main(void) {
  int cells[16][16] = {{0}};
  int pass, row, col, total = 0;
  for (pass = 1; pass <= 500; ++pass)
    for (row = 0; row < 16; ++row)
      for (col = 0; col < 16; ++col) {
        cells[row][col] += row + col;
        total += cells[row][col];
      }
  return total;
}
