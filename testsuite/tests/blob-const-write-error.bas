DIM Data AS BLOB(8)
Inspect(Data)

FUNC Inspect(CONST B AS BLOB)
  B(0) = 1
ENDFUNC
