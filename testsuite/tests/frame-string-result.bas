PRINT Echo$("HELLO", 5)

FUNC Echo$(S$, N)
  IF N = 0 THEN RETURN S$
  RETURN Echo$(S$, N - 1)
ENDFUNC
