' Track a running total and print the result with a label.
OPTION EXPLICIT
DIM squares(5) AS INTEGER
DIM n AS INTEGER
DIM total AS INTEGER
DIM label AS STRING = "Sum of squares"
FOR n = 1 TO 5
    squares(n) = n * n
    total = total + squares(n)
NEXT n
PRINT label; " = "; total
