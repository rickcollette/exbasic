' Constant operations with faster code: powers of two, products and signs.
' The values are not known by the compiler.
DATA V() = 0, 1, 7, 255, 256, 1000, 32767, -1, -7, -8, -255, -256, -1000, -32768
FOR J = 0 TO 13
  X = V(J)
  PRINT X; " "; X MOD 2; " "; X MOD 16; " "; X MOD 256; " "; X MOD 512;
  PRINT " "; X / 2; " "; X / 8; " "; X / 256; " "; X / 512; " "; X / 16384
  PRINT 10 * X; " "; 40 * X; " "; 256 * X; " "; -1 * X;
  PRINT " "; X < 0; X >= 0; X = -1; X > -1; X <= -1
NEXT J
