' Repeated fixed-depth call chains.
FUNCTION sum(n)
  IF n = 0 THEN
    RETURN 0
  END IF
  RETURN n + sum(n - 1)
END FUNCTION

FUNCTION main()
  DIM i
  DIM total = 0
  FOR i = 0 TO 19999
    total = total + sum(16)
  NEXT i
  RETURN total
END FUNCTION
