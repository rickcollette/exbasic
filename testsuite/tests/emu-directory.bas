' Directory read in the simulator, in the format of DOS 2
OPEN #1,8,0,"D:DIRTEST1.QQQ" : FOR I=1 TO 126 : PUT #1,65 : NEXT : CLOSE #1
OPEN #1,8,0,"D:DIRTEST2.QQQ" : PUT #1,65 : CLOSE #1
OPEN #1,6,0,"D:DIRTEST?.QQQ"
PRINT ERR()
REPEAT
 INPUT #1,A$
 E = ERR()
 IF E < 128 THEN PRINT "["; A$; "]"
UNTIL E > 127
PRINT E
