' BASIC has inclusive upper bounds and checked indexing.
FUNCTION main()
  DIM a(255) AS INTEGER
  DIM x = 1
  DIM i
  DIM slot
  FOR i = 0 TO 249999
    slot = i MOD 256
    a(slot) = a(slot) + i
    x = x + a((i + 3) MOD 256)
  NEXT i
  RETURN x
END FUNCTION
