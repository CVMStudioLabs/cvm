' Keep argument copies and mutable locals distinct across recursive calls.
FUNCTION collect(n)
  DIM saved = n
  IF n > 0 THEN
    n = n - 1
    saved = saved + collect(n)
  END IF
  RETURN saved
END FUNCTION

FUNCTION main()
  DIM n = 5
  PRINT collect(n)
  PRINT n
  RETURN 0
END FUNCTION
