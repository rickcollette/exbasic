DIM Data AS BLOB(5)
DIM Empty AS BLOB(0)

PRINT LEN(Data)
Data(0) = 65
Data(4) = 255
PRINT Data(0), Data(4)
PRINT ADR(Data) = &Data

' Current length is zero, so these do not invoke CIO even on channel 7.
BPUT #7, Data RESULT Count, Status
PRINT Count, Status
BGET #7, Empty RESULT Count, Status
PRINT LEN(Empty), Count, Status
