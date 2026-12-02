' TEXT has a 16-bit length and a declared capacity larger than STRING.
DIM Message AS TEXT(1024)
DIM Excerpt AS TEXT(32)

' STRING values widen implicitly when assigned to TEXT.
Message = "A TEXT buffer can be larger than 255 bytes."
Append(Message, " It keeps a 16-bit length.")
PRINT "Length="; LEN(Message)
PRINT Message
Excerpt = Message[2, 20]
PRINT "Slice:"
PRINT Excerpt

' ADR points to the first data byte. The 16-bit length is two bytes before it.
' This creates 300 visible characters without allocating a 300-byte STRING.
DPOKE ADR(Message) - 2, 300
MSET ADR(Message), 300, 42
PRINT "Length="; LEN(Message)
PRINT Message

FUNC Append(BYREF Destination AS TEXT, CONST Suffix AS STRING)
  Destination = Destination + Suffix
ENDFUNC
