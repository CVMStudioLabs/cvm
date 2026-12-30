' Pass the results of two nested calls into a third.
FUNCTION bias()
  RETURN 3
END FUNCTION

FUNCTION twice(x)
  RETURN x * 2
END FUNCTION

FUNCTION combine(x,y)
  RETURN x + y
END FUNCTION

FUNCTION main()
  DIM total = 0
  FOR i = 0 TO 29999
    total = total + combine(twice(i),bias())
  NEXT i
  RETURN total
END FUNCTION
