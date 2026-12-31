' A string that was never assigned as BYREF argument
DIM A$(1)
IF PEEK(20)=300 THEN G$="X" : H$="X"
ADD1(A$(0)) : PRINT "[";A$(0);"]"
ADD1(A$(0)) : PRINT "[";A$(0);"]"
ADD1(G$) : PRINT "[";G$;"]"
ADD1(G$) : PRINT "[";G$;"]"
TWICE(H$) : PRINT H$
FUNC ADD1(BYREF S AS STRING)
 S = S + "A"
ENDFUNC
FUNC TWICE(BYREF S AS STRING)
 ADD1(S) : ADD1(S)
ENDFUNC
