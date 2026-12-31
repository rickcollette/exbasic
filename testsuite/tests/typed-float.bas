' Variables declared with AS FLOAT, and LONG and UWORD in floating point
DIM L AS LONG
DIM U AS UWORD
DIM F AS FLOAT
DIM LA(3) AS LONG
L = -2147483647L : L = L - 1
A% = L : PRINT A% : A% = ABS(L+1) : PRINT A%
L = 7 : U = 50000
F = L / 2 : PRINT F;" ";F*2;" ";-F
F = U : PRINT F : F = U + 0.5 : PRINT F : F = L MOD 4 : PRINT F : F = U MOD 7 : PRINT F
PRINT L*1.5;" ";L>6.5;" ";U<50000.5;" ";SQR(L*7);" ";L/2;" ";0L*1.0;" ";5U+0.5
L = 100000000L : F = L : PRINT F : L=1234567890L : F=L : PRINT F : L=99L : F=L:PRINT F:L=-100L:F=L:PRINT F
FUNC Area(R AS FLOAT, N AS LONG) AS FLOAT
  DIM Z AS FLOAT
  LOCAL Q AS FLOAT
  Q = R * R
  Z = Q * N + 0.25
  RETURN Z
ENDFUNC
PRINT Area(1.5, 100000L)
F = Area(2, 3) : PRINT F
FUNC Half(X AS WORD) H AS FLOAT
  H = X / 2.0
ENDFUNC
PRINT Half(5); " "; STR$(F); " "; INT(F)
IF F > 12 THEN PRINT "GT"
F% = 1.25 : PRINT F; F%
P = ADR(F) : Q=&F% : PRINT P=Q
X = 3 : F = X : PRINT F
