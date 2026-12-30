' Bounds and explicit steps are captured once even when reassigned.
DIM limit = 4
DIM stride = 2
DIM total = 0
FOR i = 1 TO limit
  limit = 0
  IF i = 2 THEN
    CONTINUE FOR
  END IF
  FOR j = 1 TO 3 STEP stride
    stride = 1
    total = total + j
  NEXT j
NEXT i
PRINT total
PRINT i
