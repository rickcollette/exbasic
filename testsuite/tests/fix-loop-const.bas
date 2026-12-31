' The value at the start of the loop is not a constant in the loop
I=0
WHILE I<3
  PRINT "x";
  I=I+1
WEND
PRINT I
I=0
REPEAT
  I=I+1
  PRINT I;
UNTIL I>3
PRINT
K=3
DO
  K=K-1
  IF K=0 THEN EXIT
LOOP
PRINT K
C=0 : S=5
DO WHILE C<4
  C=C+1
  S=S+C
LOOP
PRINT C;",";S
' Known values are still used after the end of an IF
Q=1
IF C=0 THEN Q=2
PRINT Q
' Negative constants
A=3 : B=-4
IF B>-30
  PRINT "GREATER"
ELSE
  PRINT "LESS"
ENDIF
IF B=-4 AND A<>-3 THEN PRINT "EQUAL"
