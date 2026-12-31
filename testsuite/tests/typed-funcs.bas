' The type of an expression is found also with functions in it, and in the listings
DIM T AS TEXT(20)
DIM S AS STRING(20)
DIM L AS LONG
DIM U AS UWORD
T="HELLO":S="ABC":L=70000L:U=65535
PRINT (LEN(T)+1)*U;" ";LEN(S)+U;" ";(LEN(S)=3)+L;" ";((LEN(T)=5) AND LEN(S)=3)+L;" ";LEN(TOSTRING(T))+L
PRINT ((CWORD(L)=4464)+1)*L;" ";((CLONG(U)+1)=65536)+U;" ";ADR(T)-ADR(T)+L;" ";(LEN(S+"A)")=5)+L;" ";ERR()*0+L
IF ((CUWORD(L)+1)=4465) AND LEN(T)=5 THEN PRINT "OK"
