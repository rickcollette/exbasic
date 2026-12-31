' Channels that are not valid give the error 134, and do nothing else
DATA C() = 8, 16, -1, 256, 7
DIM B(9) BYTE
X = 5 : Y = 6 : A$ = "old"
FOR I = 0 TO 4
  N = C(I)
  PRINT #N, "lost"
  E1 = ERR()
  PUT #N, 65
  E2 = ERR()
  GET #N, X
  E3 = ERR()
  CLOSE #N
  E4 = ERR()
  OPEN #N, 4, 0, "D:NOFILE"
  E5 = ERR()
  XIO 3, #N, 4, 0, "D:NOFILE"
  E6 = ERR()
  BGET #N, &B, 5
  E7 = ERR()
  BPUT #N, &B, 5
  E8 = ERR()
  INPUT #N, A$
  E9 = ERR()
  NOTE #N, S, T
  PRINT E1; ","; E2; ","; E3; ","; E4; ","; E5; ","; E6; ","; E7; ","; E8; ","; E9; ",["; A$; "]"
NEXT I
