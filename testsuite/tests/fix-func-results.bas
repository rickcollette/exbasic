' Two results of the same string FUNC, results in declared variables and
' parameters with the name of a declared global
DIM L AS LONG
DIM U AS UWORD
DIM X AS LONG
X=70000L
FUNC G$(N)
 IF N=1 THEN RETURN "one"
 RETURN "two"
ENDFUNC
FUNC J$(A$, B$)
 RETURN A$+"/"+B$
ENDFUNC
FUNC Q$()
 IF G$(1)=G$(2) THEN PRINT "BAD"
 RETURN J$(G$(1),G$(2))
ENDFUNC
FUNC P(X)
 LOCAL Y
 Y=X+1
 RETURN Y
ENDFUNC
FUNC F() A, B AS LONG
 A=5 : B=100000L
ENDFUNC
FUNC F2() A, B AS UWORD
 A=5 : B=50000U
ENDFUNC
PRINT G$(1)=G$(2)
PRINT G$(1)<G$(2)
PRINT G$(1);G$(2);G$(1)+G$(2)
PRINT J$(G$(1),G$(2))
PRINT Q$()
PRINT P(5)
PRINT X
A, L = F() : PRINT L
A, U = F2() : PRINT U
