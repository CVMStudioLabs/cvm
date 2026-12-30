' Accumulate a weighted count of samples in three ranges.
FUNCTION main()
  DIM sample = 1
  DIM total = 0
  DIM i
  FOR i = 0 TO 249999
    sample = sample * 17 MOD 65521
    IF sample < 20000 THEN
      total = total + 1
    ELSEIF sample < 40000 THEN
      total = total + 3
    ELSE
      total = total + 7
    END IF
  NEXT i
  RETURN total
END FUNCTION
