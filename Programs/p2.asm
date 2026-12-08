; Program 2: sum of first 9 even numbers (original)
LDI R1, 0       ; sum
LDI R2, 2       ; current even number
LDI R3, 9       ; counter
LDI R4, 2       ; step
LDI R5, 1       ; one
loop: ADD R1, R2
ADD R2, R4
SUB R3, R5
JNZ loop
ST R1, 250
HLT