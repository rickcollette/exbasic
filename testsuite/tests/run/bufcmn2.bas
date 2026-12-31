' Second program of mem-run-common: its variables, larger than the ones of the
' first program, and its arrays can't use the saved values.
DIM S AS STRING(4)
COMMON A$, S$, C$, N
DIM W(3000)
? A$; "/"; S$; "/"; C$; "/"; N; "/"; LEN(S$)
