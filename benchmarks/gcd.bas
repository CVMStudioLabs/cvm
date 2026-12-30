' Sum greatest common divisors using Euclid's algorithm.
FUNCTION main()
  DIM total = 0
  DIM i
  DIM a
  DIM b
  DIM r
  FOR i = 1 TO 40000
    a = 65535
    b = i
    WHILE b
      r = a MOD b
      a = b
      b = r
    WEND
    total = total + a
  NEXT i
  RETURN total
END FUNCTION
