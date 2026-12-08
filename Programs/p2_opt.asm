; Program 2 optimized: uses DEC
; adds 9 + 8 + ... + 1 = 45, then doubles it
LDI R1, 0       ; sum
LDI R3, 9       ; counter
loop: ADD R1, R3
DEC R3
JNZ loop
ADD R1, R1      ; 45 * 2 = 90
ST R1, 250
HLT