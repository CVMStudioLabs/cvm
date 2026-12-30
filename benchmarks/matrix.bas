' Exercise two independent bounds checks per access in row-major order.
FUNCTION main()
  DIM cells(15,15)
  DIM total = 0
  DIM row
  DIM col
  FOR pass = 1 TO 500
    FOR row = 0 TO 15
      FOR col = 0 TO 15
        cells(row,col) = cells(row,col) + row + col
        total = total + cells(row,col)
      NEXT col
    NEXT row
  NEXT pass
  RETURN total
END FUNCTION
