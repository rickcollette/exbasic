' RUN and COMMON: the received strings are cut to the declared size and the
' saved values are not overwritten (BUG-09, BUG-56, BUG-57)
COMMON A$, S$, C$, N
A$ = "FIRST" : S$ = "ABCDEFGH" : C$ = "THIRD" : N = 1234
DIM Y(12000)
F = FRE()
DIM X(F - 900) BYTE
? "RUNNING"
RUN "D:BUFCMN2.XEX"
