' Direct CIO status and actual-transfer count results.
DIM Data(4) BYTE
FOR I = 0 TO 4
  Data(I) = 65 + I
NEXT

OPEN #1, 8, 0, "D:RESULT.TXT" RESULT Status
PRINT "OPEN STATUS="; Status

IF Status = 1
  BPUT #1, ADR(Data), 5 RESULT Count, Status
  PRINT "WROTE="; Count; " STATUS="; Status
  CLOSE #1 RESULT Status
  PRINT "CLOSE STATUS="; Status
ENDIF

' The remaining single-CIO RESULT forms are shown in a branch that is not
' executed by this file-writing demonstration.
IF 0
  XIO 13, #1, 0, 0, "D:" RESULT Status
  NOTE #1, Sector, Offset RESULT Status
  POINT #1, Sector, Offset RESULT Status
ENDIF
