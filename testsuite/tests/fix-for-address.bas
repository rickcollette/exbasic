' The counter of a FOR changed with its address
I=0 : P=&I : N=0
FOR I=1 TO 2
 N=N+1
 IF N=1 THEN DPOKE P,$8000
 IF N=3 THEN EXIT
 PRINT I
NEXT
PRINT "END "; I; " "; N
