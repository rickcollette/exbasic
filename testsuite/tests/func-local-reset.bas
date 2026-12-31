' The strings of a FUNC are empty in each call, also after a call that left
' other values in the same memory, and LOCAL in a loop clears them each time
FUNC Fill$(N) R$
  LOCAL A$
  IF N THEN A$ = "text" : R$ = "result"
  R$ = R$ + A$
ENDFUNC
FUNC Again$()
  LOCAL S$
  FOR I = 1 TO 3
    LOCAL B$
    B$ = B$ + "x"
    S$ = S$ + B$ + "."
  NEXT I
  RETURN S$
ENDFUNC
FUNC Many(N) A, B AS LONG, C
  A = N : B = 100000L : C = N * 2
ENDFUNC
PRINT "["; Fill$(1); "]"
PRINT "["; Fill$(0); "]"
PRINT "["; Again$(); "]"
DIM L AS LONG
X, L, Y = Many(4)
PRINT X; Y
PRINT L
