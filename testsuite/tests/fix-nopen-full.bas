' NOPEN with a full string: the memory after it does not change
DIM A AS STRING(10)
DIM B AS STRING(10)
A="1234567890" : B="ABC"
NOPEN 1,4,0,A
PRINT A;" ";B;" ";LEN(B);" ";DPEEK($304)=ADR(A)+1
C$="X" : FOR I=1 TO 254:C$=C$+"Y":NEXT
NOPEN 1,4,0,C$
PRINT LEN(C$)
