' Branching recursion.
FUNCTION fib(n)
  IF n < 2 THEN
    RETURN n
  END IF
  RETURN fib(n - 1) + fib(n - 2)
END FUNCTION

FUNCTION main()
  RETURN fib(28)
END FUNCTION
