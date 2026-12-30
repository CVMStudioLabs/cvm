' Reproduce the values using words. BASIC has no volatile narrow locals.
FUNCTION main()
  DIM total = 0
  DIM i
  DIM octet
  DIM sample
  FOR i = 0 TO 149999
    octet = i MOD 256
    sample = (i MOD 32768) - 16000
    total = total + octet + sample
  NEXT i
  RETURN total
END FUNCTION
