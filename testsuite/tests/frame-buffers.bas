PRINT Digits(8)
PRINT TextLength()
PRINT BlobValue()

FUNC Digits(N AS WORD) AS STRING
  DIM Out AS STRING(20)
  IF N = 0 THEN RETURN "0"
  Out = Digits(N - 1)
  Out =+ CHR$(48 + N)
  RETURN Out
ENDFUNC

FUNC TextLength() AS WORD
  DIM T AS TEXT(300)
  T = "A local TEXT buffer lives in this call frame."
  RETURN LEN(T)
ENDFUNC

FUNC BlobValue() AS WORD
  DIM B AS BLOB(16)
  B(3) = 77
  RETURN B(3)
ENDFUNC
