; Program 3: smallest element of the array
DATA 128: 16, 73, 25, 9, 89, 60, 25, 7
LD R1, 128      ; smallest so far
LDI R2, 129     ; pointer
LDI R3, 7       ; elements left
LDI R4, 1       ; one
loop: LDX R5, R2
CMP R5, R1
JN update
next: ADD R2, R4
SUB R3, R4
JNZ loop
ST R1, 251
HLT
update: MOV R1, R5
JMP next