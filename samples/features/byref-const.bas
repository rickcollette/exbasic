' BYREF changes caller storage; CONST accepts expressions but is read-only.
FUNC Append(BYREF Destination AS STRING, CONST Suffix AS STRING)
  Destination =+ Suffix
ENDFUNC

FUNC Decorate(CONST Text AS STRING) AS STRING
  RETURN "[" + Text + "]"
ENDFUNC

DIM Message AS STRING(16)
Message = "ATARI"
Append(Message, " 8-BIT")
PRINT Message
PRINT Decorate(Message)
