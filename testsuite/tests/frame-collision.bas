FUNC Deep(N AS WORD) AS WORD
  DIM Scratch AS BLOB(1000)
  Scratch(0) = N
  IF N = 0 THEN RETURN Scratch(0)
  RETURN Deep(N - 1)
ENDFUNC

PRINT "Start"
PRINT Deep(100)
PRINT "Never"
