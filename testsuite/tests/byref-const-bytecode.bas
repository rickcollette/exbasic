FUNC Append(BYREF Dest AS STRING, CONST Source AS STRING)
  Dest =+ Source
ENDFUNC

DIM Value AS STRING(5)
Value = "A"
Append(Value, "BC" + "DE")
PRINT Value
