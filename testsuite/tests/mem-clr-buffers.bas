' CLR keeps the declared strings usable, also inside a FUNC (BUG-08, MEM-06)
DIM S AS STRING(10)
DIM T AS TEXT(300)
DIM B AS BLOB(500)
DIM A(20)
S = "HELLO" : T = "WORLD" : B(499) = 9 : A(3) = 7 : N = 5
PRINT S; A(3); N; B(499)
PRINT T
CLR
PRINT "["; S; "]"; LEN(T); N; B(499)
S = "ABCDEFGHIJ" : B(499) = 3 : T = "AGAIN"
PRINT S
PRINT T
PRINT TWICE(21)
PRINT "["; S; "]"; LEN(T)
S = "0123456789" : T = "END"
PRINT S
PRINT T

FUNC TWICE(V)
  CLR
  RETURN V + V
ENDFUNC
