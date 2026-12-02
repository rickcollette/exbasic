' BYREF aliases mutable caller storage and uses the caller capacity.
FUNC AddMarks(BYREF S AS STRING, N AS WORD)
  IF N <= 0 THEN EXIT
  S =+ "!"
  AddMarks(S, N - 1)
ENDFUNC

' Unmodified typed strings retain by-value behavior.
FUNC ChangeCopy(S AS STRING)
  S = "CHANGED"
ENDFUNC

' CONST accepts expressions and an explicitly typed result needs no suffix.
FUNC Bracket(CONST S AS STRING) AS STRING
  RETURN "[" + S + "]"
ENDFUNC

FUNC Twice(Value AS WORD) AS WORD
  LOCAL Result AS WORD
  Result = Value * 2
  RETURN Result
ENDFUNC

DIM Small AS STRING(6)
Small = "ABC"
AddMarks(Small, 5)
PRINT Small
ChangeCopy(Small)
PRINT Small
PRINT Bracket("A" + "B")
PRINT Twice(7)
