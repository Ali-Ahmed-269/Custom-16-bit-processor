; XOR demo
LDI R1, 12      ; 1100
LDI R2, 10      ; 1010
LDI R3, 5
XOR R1, R2      ; R1 = 0110 = 6
XOR R3, R3      ; R3 = 0, Z = 1
ST R1, 252
HLT