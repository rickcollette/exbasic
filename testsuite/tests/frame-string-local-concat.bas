FUNC Rev$(S$)
  LOCAL R$
  IF LEN(S$) <= 1 THEN RETURN S$
  R$ = Rev$(S$[2]) + S$[1, 1]
  RETURN R$
ENDFUNC

PRINT Rev$("abcdef")
