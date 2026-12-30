' Change both operands on every iteration.
FUNCTION main()
  DIM x = 1
  DIM i
  FOR i = 1 TO 250000
    x = x * i + i
  NEXT i
  RETURN x
END FUNCTION
