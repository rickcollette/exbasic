DIM Data AS BLOB(8)
Data(0) = 7

Mutate(Data)
PRINT ReadFirst(Data)

FUNC Mutate(BYREF B AS BLOB)
  B(0) = B(0) + 1
ENDFUNC

FUNC ReadFirst(CONST B AS BLOB) AS WORD
  RETURN B(0)
ENDFUNC
