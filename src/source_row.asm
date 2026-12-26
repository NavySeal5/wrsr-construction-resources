; Stubs for the hooks in the middle of game functions. See source_row.h.
; An additional slot class is 3E9h (aluminium) or 40000000h and more. The absolute jumps do not
; change registers.
EXTERN acceptsSourceRow:PROC
EXTERN sourceRowsDiffer:PROC
EXTERN sourceRowTextResume:QWORD
EXTERN sourceRowClickNative:QWORD
EXTERN sourceRowClickClass16:QWORD
EXTERN sourceRowClickClass17:QWORD
EXTERN sourceRowClickAccept:QWORD
EXTERN sourceRowClickReject:QWORD
EXTERN sourceRowLoadResume:QWORD
EXTERN sourceRowTexts:DWORD
EXTERN sourceRowTextCount:DWORD

.code
; 7AF5EF: xmm1 has the slot class. Out: edx = resource name text, ebx = building type text,
; ecx = slot class. No call, so rax is the only other register that the stub uses. It keeps it.
sourceRowTextStub PROC
    movd ecx, xmm1
    cmp ecx, 3E9h
    je additional
    cmp ecx, 40000000h
    jge additional
    lea edx, [rcx+604h]
    lea ebx, [rcx+618h]
    jmp qword ptr [sourceRowTextResume]
additional:
    push rax
    lea rax, sourceRowTexts
    mov edx, sourceRowTextCount
search:
    test edx, edx
    jz missing
    cmp dword ptr [rax], ecx
    je found
    add rax, 16
    dec edx
    jmp search
found:
    mov edx, [rax+4]
    mov ebx, [rax+8]
    jmp done
missing:
    mov edx, 5F4h           ; "nothing assigned"
    mov ebx, 5F4h
done:
    pop rax
    mov ecx, 1              ; The next native compares then change nothing.
    jmp qword ptr [sourceRowTextResume]
sourceRowTextStub ENDP

; 1F086B: r15d = slot class, r13 = world, r14 = clicked building. The stack is
; aligned and has shadow space. Both exits come after calls in the game, so the
; volatile registers are not live.
sourceRowClickStub PROC
    cmp r15d, 3E9h
    je additional
    cmp r15d, 40000000h
    jge additional
    cmp r15d, 16h
    je class16
    cmp r15d, 17h
    je class17
    lea eax, [r15-18h]
    jmp qword ptr [sourceRowClickNative]
class16:
    jmp qword ptr [sourceRowClickClass16]
class17:
    jmp qword ptr [sourceRowClickClass17]
additional:
    mov rcx, r13
    mov rdx, r14
    mov r8d, r15d
    call acceptsSourceRow
    test al, al
    jne accept
    jmp qword ptr [sourceRowClickReject]
accept:
    jmp qword ptr [sourceRowClickAccept]
sourceRowClickStub ENDP

; 215817: r14 = building, rcx = slot count of the definition. The stack is aligned.
; Does the four stolen instructions. If the counts are equal but the game must make the list
; again, rax gets a value that is not equal to rcx. All other registers stay as they are.
sourceRowLoadStub PROC
    lea rbx, [r14+0F78h]
    mov rax, [rbx+8]
    sub rax, [rbx]
    sar rax, 4
    cmp rcx, rax
    jne resume
    sub rsp, 0C0h           ; shadow space, xmm0 to xmm5 and 7 registers
    movdqu xmmword ptr [rsp+20h], xmm0
    movdqu xmmword ptr [rsp+30h], xmm1
    movdqu xmmword ptr [rsp+40h], xmm2
    movdqu xmmword ptr [rsp+50h], xmm3
    movdqu xmmword ptr [rsp+60h], xmm4
    movdqu xmmword ptr [rsp+70h], xmm5
    mov [rsp+80h], rax
    mov [rsp+88h], rcx
    mov [rsp+90h], rdx
    mov [rsp+98h], r8
    mov [rsp+0A0h], r9
    mov [rsp+0A8h], r10
    mov [rsp+0B0h], r11
    mov rcx, r14
    call sourceRowsDiffer
    test al, al
    mov rax, [rsp+80h]
    mov rcx, [rsp+88h]
    je restore
    lea rax, [rcx+1]
restore:
    mov rdx, [rsp+90h]
    mov r8, [rsp+98h]
    mov r9, [rsp+0A0h]
    mov r10, [rsp+0A8h]
    mov r11, [rsp+0B0h]
    movdqu xmm0, xmmword ptr [rsp+20h]
    movdqu xmm1, xmmword ptr [rsp+30h]
    movdqu xmm2, xmmword ptr [rsp+40h]
    movdqu xmm3, xmmword ptr [rsp+50h]
    movdqu xmm4, xmmword ptr [rsp+60h]
    movdqu xmm5, xmmword ptr [rsp+70h]
    add rsp, 0C0h
resume:
    jmp qword ptr [sourceRowLoadResume]
sourceRowLoadStub ENDP
END
