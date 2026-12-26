; Test thunks: they enter the stubs with the game registers and catch the jumps.
EXTERN sourceRowTextStub:PROC
EXTERN sourceRowClickStub:PROC
EXTERN sourceRowLoadStub:PROC

.data?
result QWORD ?

.code
; void runTextStub(int slotClass, TextResult* out)
runTextStub PROC
    push rbx
    mov result, rdx
    movd xmm1, ecx
    mov eax, 0A1h
    mov ecx, 0C1h
    mov edx, 0D1h
    mov ebx, 0B1h
    mov r8d, 81h
    mov r9d, 91h
    mov r10d, 101h
    mov r11d, 111h
    jmp sourceRowTextStub
runTextStub ENDP

textResumeTarget PROC
    push rax
    mov rax, result
    mov [rax], edx
    mov [rax+4], ebx
    mov [rax+8], ecx
    pop rcx                 ; the rax of the stub
    ; Add the registers that the stub must keep.
    add ecx, r8d
    add ecx, r9d
    add ecx, r10d
    add ecx, r11d
    mov [rax+12], ecx
    pop rbx
    ret
textResumeTarget ENDP

; void runClickStub(int slotClass, void* world, void* building, ClickResult* out)
runClickStub PROC
    push r13
    push r14
    push r15
    sub rsp, 20h            ; aligned stack with shadow space
    mov result, r9
    mov r15d, ecx
    mov r13, rdx
    mov r14, r8
    xor eax, eax
    jmp sourceRowClickStub
runClickStub ENDP

clickTarget MACRO labelName, number
labelName PROC
    mov rcx, result
    mov dword ptr [rcx], number
    mov [rcx+4], eax
    jmp clickDone
labelName ENDP
ENDM
clickTarget clickNativeTarget, 1
clickTarget clickClass16Target, 2
clickTarget clickClass17Target, 3
clickTarget clickAcceptTarget, 4
clickTarget clickRejectTarget, 5

clickDone PROC
    add rsp, 20h
    pop r15
    pop r14
    pop r13
    ret
clickDone ENDP

; Changes all volatile registers, as a C++ function can do.
clobberVolatiles PROC
    mov rax, -1
    mov rcx, rax
    mov rdx, rax
    mov r8, rax
    mov r9, rax
    mov r10, rax
    mov r11, rax
    pcmpeqd xmm0, xmm0
    pcmpeqd xmm1, xmm1
    pcmpeqd xmm2, xmm2
    pcmpeqd xmm3, xmm3
    pcmpeqd xmm4, xmm4
    pcmpeqd xmm5, xmm5
    ret
clobberVolatiles ENDP

loadXmm MACRO register, value
    mov eax, value
    movd register, eax
    pshufd register, register, 0
ENDM

; void runLoadStub(void* building, size_t count, LoadResult* out)
; LoadResult: rax, rcx, rbx, rdx, r8, r9, r10, r11, then xmm0 to xmm5.
runLoadStub PROC
    push rbx
    push r14
    sub rsp, 28h            ; aligned stack, as in the game
    mov result, r8
    mov r14, rcx
    loadXmm xmm0, 0A0h
    loadXmm xmm1, 0A1h
    loadXmm xmm2, 0A2h
    loadXmm xmm3, 0A3h
    loadXmm xmm4, 0A4h
    loadXmm xmm5, 0A5h
    mov rcx, rdx
    mov rax, 77h
    mov rbx, 0B1h
    mov rdx, 0D1h
    mov r8, 81h
    mov r9, 91h
    mov r10, 101h
    mov r11, 111h
    jmp sourceRowLoadStub
runLoadStub ENDP

loadResumeTarget PROC
    push rax
    mov rax, result
    mov [rax+8], rcx
    pop rcx
    mov [rax], rcx
    mov [rax+10h], rbx
    mov [rax+18h], rdx
    mov [rax+20h], r8
    mov [rax+28h], r9
    mov [rax+30h], r10
    mov [rax+38h], r11
    movdqu xmmword ptr [rax+40h], xmm0
    movdqu xmmword ptr [rax+50h], xmm1
    movdqu xmmword ptr [rax+60h], xmm2
    movdqu xmmword ptr [rax+70h], xmm3
    movdqu xmmword ptr [rax+80h], xmm4
    movdqu xmmword ptr [rax+90h], xmm5
    add rsp, 28h
    pop r14
    pop rbx
    ret
loadResumeTarget ENDP
END
