' The storage of the private strings must allow all its values
Grow()
Chain()
Later("0123456789")
Pointer()
Reference()
PRINT Temp$("abc")
Input1()

FUNC Grow()
  LOCAL A$, B$
  FOR I=1 TO 6
    A$ = A$ + "ab"
    B$ = "<" + B$ + ">"
  NEXT
  PRINT A$ : PRINT B$
ENDFUNC

FUNC Chain()
  LOCAL A$, B$, C$
  FOR I=1 TO 4
    A$ = B$ : B$ = C$ : C$ = "length 9."
  NEXT
  PRINT A$;B$;C$
ENDFUNC

FUNC Later(P$)
  LOCAL A$, B$
  FOR I=1 TO 2
    B$ = A$
    A$ = P$
  NEXT
  PRINT B$
ENDFUNC

FUNC Pointer()
  LOCAL X$, N, M
  N=77 : M=88
  MOVE &"hello", &X$, 6
  PRINT X$;" ";N;" ";M
ENDFUNC

FUNC Reference()
  LOCAL X$, N
  N=55
  X$ = "a"
  Fill(X$)
  PRINT X$;" ";N
ENDFUNC

FUNC Fill(BYREF Z$)
  Z$ = "filled by reference"
ENDFUNC

FUNC Temp$(P$)
  LOCAL A$, N
  N=1
  IF "x" + "y" = "xy" THEN N=2
  A$ = CHR$(ASC("AB")) + "-" + STR$(-12345)
  RETURN A$ + "/" + P$ + "/" + "a much longer string" + STR$(N)
ENDFUNC

FUNC Input1()
  LOCAL L$, N
  N=33
  INPUT ; L$
  PRINT L$;N
ENDFUNC
