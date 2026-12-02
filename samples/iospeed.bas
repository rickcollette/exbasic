' Test speed of block I/O versus
' line oriented I/O.

' Get free memory
DIM A(0) byte
DIM Line AS STRING(255)
max = FRE()

? "---------------"
? "Memory:", max

' Test BGET speed:
? "--- Read with BGET --"
? "Err:",
st = TIME
OPEN #1, 4, 0, "D:CARRERA3.BAS" RESULT status
? status,
IF status = 1
  BGET #1, ADR(A), max RESULT total, status
  ? status,
ENDIF
CLOSE #1 RESULT close_status
? close_status
? "Read:", total

' Count lines!
ptr  = ADR(A)
pend = ptr + total
lines = 0

WHILE ptr < pend
  IF PEEK(ptr) = $9b
    INC lines
  ENDIF
  INC ptr
WEND
et = TIME
? "Lines:", lines
? "Time:", et-st

' Test INPUT speed:
Line = ""
lines = 0
? "--- Read with INPUT --"
? "Err:",
st = TIME
OPEN #1, 4, 0, "D:CARRERA3.BAS" RESULT status
? status,
WHILE ERR() < 128
  INPUT #1, Line
  INC lines
WEND
? ERR(),
CLOSE #1 RESULT close_status
? close_status
et = TIME
? "Lines:", lines
? "Time:", et-st

' Test GET speed:
? "--- Read with GET --"
? "Err:",
st = TIME
OPEN #1, 4, 0, "D:CARRERA3.BAS" RESULT status
? status,

' Count lines while reading
total = 0
lines = 0
DO
  GET #1, x RESULT status
  IF status >= 128 THEN EXIT
  IF x = $9b
    INC lines
  ENDIF
  INC total
LOOP
? status,
CLOSE #1 RESULT close_status
? close_status

et = TIME
? "Read:", total
? "Lines:", lines
? "Time:", et-st

