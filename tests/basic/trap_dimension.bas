' Flattening first would alias (1,0). The second expression must never run.
DIM a(1,1)
a(-1,unexpected()) = 3

FUNCTION unexpected()
  PRINT "unexpected side effect"
  RETURN 4
END FUNCTION
