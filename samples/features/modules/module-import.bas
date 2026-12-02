' Build Math.bas with -module first, then compile this program.
IMPORT Math AS M

M.Initialize(10)
PRINT M.Add(5)
PRINT "CALLS="; M.Calls
