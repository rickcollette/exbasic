' Read a binary file directly into a bounded BLOB.
' BGET uses the declared capacity and updates LEN(Data) to the bytes read.

DIM Data AS BLOB(4096)

OPEN #1, 4, 0, "D:INPUT.BIN" RESULT Status
IF Status <> 1
  PRINT "OPEN failed: "; Status
  END
ENDIF

BGET #1, Data RESULT Count, Status
PRINT "Bytes read: "; Count
PRINT "BLOB length: "; LEN(Data)
PRINT "CIO status: "; Status

IF Count > 0
  PRINT "First byte: "; Data(0)
  PRINT "Data address: "; ADR(Data)
ENDIF

CLOSE #1 RESULT Status
PRINT "Close status: "; Status

' BLOB parameters retain the caller's capacity and data address.
IF Count > 0 THEN PRINT "Checksum: "; Checksum(Data)

FUNC Checksum(CONST Bytes AS BLOB) AS WORD
  LOCAL Total AS WORD, I AS WORD
  FOR I = 0 TO LEN(Bytes) - 1
    Total = Total + Bytes(I)
  NEXT I
  RETURN Total
ENDFUNC
