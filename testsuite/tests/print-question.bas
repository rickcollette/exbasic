' "?" with LONG, UWORD and TEXT values, and abbreviated operators
DIM L AS LONG
L=70000L
?L
PRINT L
IF L>5L THEN ? "A" EL. ? "B"
IF L<5L THEN ? "A" : ? "C" EL. ? "B"
? "END"
DIM U AS UWORD
DIM T AS TEXT(20)
U=40000U : T="TEXT VALUE"
? U : ? U>3U : ? T
? (7M.3)+1.5; " "; 1+(5E.1)*0.5
? F(1);F(0)
FUNC F(X)
 IF X T.RET.5 EL.RET.7
ENDFUNC
