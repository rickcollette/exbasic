' USR arguments check the free CPU stack, also deep in a recursion (BUG-58)
DIM ML(60) BYTE
' PLA of all the arguments; LDX #0; LDA #1; RTS
FOR I=0 TO 39 : ML(I)=$68 : NEXT
ML(40)=$A2 : ML(41)=0 : ML(42)=$A9 : ML(43)=1 : ML(44)=$60
PRINT DEEP(1)
PRINT DEEP(20)
PRINT DEEP(88)
PRINT "NOT REACHED"

FUNC DEEP(N)
  IF N > 1 THEN RETURN DEEP(N - 1)
  RETURN USR(ADR(ML),1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20)
ENDFUNC
