' Keep the low word of the same linear congruential sequence as C.
FUNCTION main()
  DIM x = 1
  DIM i
  FOR i = 0 TO 499999
    x = x * 1664525 + 1013904223
  NEXT i
  RETURN x
END FUNCTION
