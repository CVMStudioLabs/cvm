' Keep the visible increment without reentering after signed overflow.
FOR i = 2147483647 TO 2147483647
  PRINT i
NEXT i
PRINT i
FOR i = 4 TO 2
  PRINT 0
NEXT i
PRINT i
FOR i = 1 TO 10
  i = 20
NEXT i
PRINT i
