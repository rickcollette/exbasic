' Declared bounded strings use static storage and truncate at capacity
DIM Name AS STRING(5)
A$ = "abcdefgh"
Name = A$
PRINT Name, LEN(Name)
Name = "ab"
Name = Name + "cdefgh"
PRINT Name, LEN(Name)
