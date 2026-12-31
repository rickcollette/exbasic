' Floating point comparisons: overflow of the difference, negative zero, and
' the same result as the sign of the difference
Z%=0:M%=-Z%:N%=VAL("-0")
PRINT M%=Z%;N%=0;M%<0;M%>0;0<M%;N%=M%;" ";
A%=9E97:B%=-9E97:PRINT A%>B%;B%<A%;A%<B%;A%=B%;A%<>B%;" ";
A%=1.5:B%=1.5:PRINT A%=B%;A%<=B%;A%>B%
N=0
FOR I=0 TO 400
 X%=RAND(20)-10 : Y%=RAND(20)-10
 IF I&1 THEN X%=X%/7:Y%=Y%/7
 IF I&2 THEN X%=X%*1E9:Y%=Y%*1E-3
 IF I&4 THEN Y%=X%+Y%/1000
 K=INT(SGN(X%-Y%))
 P=X%<Y%:IF P<>(K<0) THEN N=N+1
 P=X%>Y%:IF P<>(K>0) THEN N=N+1
 P=X%=Y%:IF P<>(K=0) THEN N=N+1
NEXT
PRINT "BAD ";N
