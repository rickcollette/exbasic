DIM Large AS TEXT(300)
DIM Small AS TEXT(5)
DIM Other AS TEXT(20)

Large = "HELLO, TEXT"
AddBang(Large)
PRINT Size(Large)
PRINT Large
Other = "HELLO, TEXT!"
PRINT Large = Other
IF Large = Other THEN PRINT 9
Other = "ZZ"
PRINT Large < Other
PRINT Other > Large
Small = Large[7, 4]
PRINT Small

FUNC AddBang(BYREF Value AS TEXT)
  Value = Value + "!"
ENDFUNC

FUNC Size(CONST Value AS TEXT) AS WORD
  RETURN LEN(Value)
ENDFUNC

' Build a value longer than STRING's 255-byte limit directly in the buffer.
DPOKE ADR(Large) - 2, 300
MSET ADR(Large), 300, 88
Small = Large
PRINT LEN(Small)
PRINT Small
Narrow$ = TOSTRING(Large)
PRINT LEN(Narrow$)
