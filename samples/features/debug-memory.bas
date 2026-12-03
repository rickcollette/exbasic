' Compile with -g -memory-report to inspect globals, fixed buffers, frames,
' caller-owned return temporaries, reachable routines, and optimizer selection.
DIM Banner AS STRING(24)
DIM Log AS TEXT(512)
DIM Packet AS BLOB(128)

Banner = "DEBUG METADATA"
PRINT Banner
PRINT Decorate$(Banner)
PRINT Accumulate(12L)

' This routine is deliberately not called. With reachability pruning, it is
' reported as discarded and contributes neither code nor frame storage.
FUNC Dead()
  PRINT "THIS ROUTINE IS NOT EMITTED"
ENDFUNC

FUNC Decorate$(CONST Value AS STRING)
  LOCAL Result$
  Result$ = "[" + Value + "]"
  RETURN Result$
ENDFUNC

FUNC Accumulate(Limit AS LONG) AS LONG
  LOCAL Total AS LONG
  LOCAL Index AS LONG
  Index = 1L
  WHILE Index <= Limit
    Total = Total + Index
    Index = Index + 1L
  WEND
  RETURN Total
ENDFUNC
