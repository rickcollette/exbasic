' LONG and UWORD in any place of an expression
DIM L AS LONG
DIM U AS UWORD
DIM LA(3) AS LONG, UA(3) AS UWORD
X = -3
L = 100000L : U = 40000
PRINT "L=";L;" U=";U;" ";1+U;" ";1+L
PRINT L;",";-L;",";L-L;",";ABS(-L);",";SGN(-L);SGN(L-L);SGN(L);SGN(U)
PRINT "[";STR$(L);"]";STR$(U+1);LEN(STR$(L*2))
IF L THEN PRINT "T"
IF L-L THEN PRINT "BAD"
IF NOT L THEN PRINT "BAD"
IF U THEN PRINT "T"
IF U > -1 THEN PRINT "U>-1"
IF -1 < U THEN PRINT "-1<U"
IF X < U THEN PRINT "X<U"
IF U + X > 39996 THEN PRINT "SUM"
PRINT U+X;" ";U>X;" ";X>U;" ";U>30000;" ";30000<U
INC L : INC U : PRINT L;" ";U
DEC L : DEC L : DEC U : DEC U : PRINT L;" ";U
L = 65535 : INC L : PRINT L : DEC L : PRINT L
L = 0 : DEC L : PRINT L : INC L : PRINT L
LA(1) = 5L : INC LA(1) : PRINT LA(1) : UA(1)=65535 : INC UA(1) : PRINT UA(1)
U = 1536 : POKE U, 7 : PRINT PEEK(U);PEEK(U+0L); " ";DPEEK(U)&255
L = 2 : U = 1 : LA(L) = 9 : PRINT LA(2);LA(U)
IF L=2 AND U=1 THEN PRINT "AND"
Y = L=2 AND X=-3 : PRINT Y
Y = L AND U : PRINT Y
PRINT CWORD(L);CUWORD(L);CLONG(U);CLONG(L)
' Functions before the value that gives the type, also in the listings
PRINT LEN("A)"$41"B")+L; LEN "ABC"+L; ASC("A")*L; VAL("7")+L; CWORD(L)+L; INSTR("AB","B")+U
PRINT (ERR()&0)+L; (KEY()&0)+L; (FRE()&0)+L; ABS(-3)+L; CUWORD(X)+L; CLONG(X)*2
