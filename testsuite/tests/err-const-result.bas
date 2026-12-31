FUNC G$() R$, N
  R$="abc" : N=1
ENDFUNC
FUNC H(CONST C$)
  C$, N = G$()
ENDFUNC
