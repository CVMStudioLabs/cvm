' Nested, forward and discarded-result calls without any runtime library.
GLOBAL saved
FUNCTION main()
  CALL remember(combine(twice(4), bias()))
  RETURN saved - 83
END FUNCTION

SUB remember(value)
  saved = value
END SUB

FUNCTION combine(leftValue, rightValue)
  RETURN leftValue * 10 + rightValue
END FUNCTION

FUNCTION twice(n)
  RETURN n + n
END FUNCTION

FUNCTION bias()
  RETURN 3
END FUNCTION
