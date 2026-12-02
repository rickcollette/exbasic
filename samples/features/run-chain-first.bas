' Compile with -run-workspace:$0500 to relocate the RUN workspace.
' Install the second program as D:RUNNEXT.XEX before running this one.
COMMON Counter, Message$
Counter = 41
Message$ = "PASSED THROUGH COMMON"
PRINT "STARTING NEXT PROGRAM"
RUN "D:RUNNEXT.XEX" RESULT Status
PRINT "RUN FAILED, STATUS="; Status
