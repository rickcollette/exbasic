' UWORD keeps the fast 16-bit representation and compares/divides unsigned.
' LONG is a signed 32-bit value. Arithmetic wraps in two's-complement.
DIM Address AS UWORD
DIM Bytes AS UWORD
DIM Product AS LONG

Address = 65535U
Bytes = Half(Address - 1U)
Product = Scale(Bytes, 100000L)

PRINT "ADDRESS"
PRINT Address
PRINT "HALF"
PRINT Bytes
PRINT "PRODUCT"
PRINT Product
PRINT "WRAP"
PRINT 2147483647L + 1L

' WORD mixed with UWORD promotes to LONG.
PRINT "MIXED"
PRINT AddSigned(-2, Address)

FUNC Half(Value AS UWORD) AS UWORD
  RETURN Value / 2U
ENDFUNC

FUNC Scale(Value AS UWORD, Factor AS LONG) AS LONG
  LOCAL Extended AS LONG
  Extended = Value
  RETURN Extended * Factor
ENDFUNC

FUNC AddSigned(Delta AS WORD, Value AS UWORD) AS LONG
  RETURN Delta + Value
ENDFUNC
