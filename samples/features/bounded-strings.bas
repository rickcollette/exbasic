' Fixed-capacity strings use only the storage they declare.
DIM Greeting AS STRING(12)

Greeting = "HELLO"
PRINT Greeting; " capacity is 12 bytes"

' Values computed at run time are truncated to the destination capacity.
Left$ = "ATARI "
Right$ = "COMPUTER"
Greeting = Left$ + Right$
PRINT Greeting
PRINT "LENGTH="; LEN(Greeting)
