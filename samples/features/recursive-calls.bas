' Each recursive call preserves its parameter and LOCAL values.
FUNC TRIANGLE(N)
  LOCAL Previous
  IF N <= 0 THEN RETURN 0
  Previous = N - 1
  RETURN N + TRIANGLE(Previous)
ENDFUNC

FOR I = 1 TO 12
  PRINT I; " -> "; TRIANGLE(I)
NEXT
