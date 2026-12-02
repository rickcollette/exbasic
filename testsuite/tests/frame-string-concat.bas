FUNC Rev$(S$)
  IF LEN(S$) <= 1 THEN RETURN S$
  RETURN Rev$(S$[2]) + S$[1, 1]
ENDFUNC

PRINT Rev$("abcdef")
