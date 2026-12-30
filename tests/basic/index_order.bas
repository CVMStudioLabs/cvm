' Each subscript executes once, left to right.
DIM grid(1,2,3,4)
grid(observe(1),observe(2),observe(3),observe(4)) = 42
PRINT grid(1,2,3,4)
PRINT grid(0,0,0,0)

FUNCTION observe(n)
  PRINT n
  RETURN n
END FUNCTION
