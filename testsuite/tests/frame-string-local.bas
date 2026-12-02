FUNC Echo$(S$, N)
  LOCAL R$
  IF N = 0 THEN RETURN S$
  R$ = Echo$(S$, N - 1)
  RETURN R$
ENDFUNC

A$ = Echo$("HELLO", 5)
PRINT A$
