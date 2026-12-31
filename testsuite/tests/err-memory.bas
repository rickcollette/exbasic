
? "Start"
dim array(10000)        ' 20k should be ok
? "Ok"
n = 12000 + peek(20) * 0 ' not known by the compiler, that would reject it
dim toobig(n)           ' 24k more, force memory error
? "Bad"

