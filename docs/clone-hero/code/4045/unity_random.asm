; UnityPlayer.dll of Clone Hero 1.0 (build 4045), image base 0x180000000. Bytes read from the file, decoded by hand.
; function 0xBC490: the icall UnityEngine.Random::InitState (table entry 2071)
0xBC490  40 53                 push rbx
0xBC492  48 83 EC 20           sub rsp, 0x20
0xBC496  8B D9                 mov ebx, ecx                    ; ebx = seed
0xBC498  E8 93 A6 3C 00        call 0x486B30                   ; rax = the generator's state
0xBC49D  69 CB 65 89 07 6C     imul ecx, ebx, 0x6C078965
0xBC4A3  89 18                 mov [rax], ebx                  ; x = seed
0xBC4A5  FF C1                 inc ecx
0xBC4A7  89 48 04              mov [rax+4], ecx                ; y = seed * 0x6C078965 + 1
0xBC4AA  69 C9 65 89 07 6C     imul ecx, ecx, 0x6C078965
0xBC4B0  FF C1                 inc ecx
0xBC4B2  69 D1 65 89 07 6C     imul edx, ecx, 0x6C078965
0xBC4B8  89 48 08              mov [rax+8], ecx                ; z = y * 0x6C078965 + 1
0xBC4BB  FF C2                 inc edx
0xBC4BD  89 50 0C              mov [rax+0xC], edx              ; w = z * 0x6C078965 + 1
0xBC4C0  48 83 C4 20           add rsp, 0x20
0xBC4C4  5B                    pop rbx
0xBC4C5  C3                    ret

; function 0xBCAD0: the icall UnityEngine.Random::RandomRangeInt (table entry 2075)
0xBCAD0  48 89 5C 24 08        mov [rsp+8], rbx
0xBCAD5  57                    push rdi
0xBCAD6  48 83 EC 20           sub rsp, 0x20
0xBCADA  8B FA                 mov edi, edx                    ; edi = max
0xBCADC  8B D9                 mov ebx, ecx                    ; ebx = min
0xBCADE  E8 4D A0 3C 00        call 0x486B30                   ; rax = the generator's state
0xBCAE3  4C 8B C8              mov r9, rax
0xBCAE6  3B DF                 cmp ebx, edi
0xBCAE8  7D 43                 jge 0xBCB2D                     ; min >= max: not used by the shuffle
0xBCAEA  8B 48 04              mov ecx, [rax+4]
0xBCAED  33 D2                 xor edx, edx
0xBCAEF  44 8B 00              mov r8d, [rax]
0xBCAF2  2B FB                 sub edi, ebx                    ; edi = max - min
0xBCAF4  41 C1 E0 0B           shl r8d, 11
0xBCAF8  44 33 00              xor r8d, [rax]                  ; t = x ^ (x << 11)
0xBCAFB  89 08                 mov [rax], ecx                  ; x = y
0xBCAFD  8B 48 08              mov ecx, [rax+8]
0xBCB00  89 48 04              mov [rax+4], ecx                ; y = z
0xBCB03  8B 48 0C              mov ecx, [rax+0xC]
0xBCB06  89 48 08              mov [rax+8], ecx                ; z = w
0xBCB09  8B C1                 mov eax, ecx
0xBCB0B  C1 E8 0B              shr eax, 11
0xBCB0E  41 33 C0              xor eax, r8d
0xBCB11  C1 E8 08              shr eax, 8                      ; ((w >> 11) ^ t) >> 8 = (w >> 19) ^ (t >> 8)
0xBCB14  33 C1                 xor eax, ecx
0xBCB16  41 33 C0              xor eax, r8d                    ; new w = w ^ (w >> 19) ^ t ^ (t >> 8)
0xBCB19  41 89 41 0C           mov [r9+0xC], eax
0xBCB1D  F7 F7                 div edi                         ; unsigned: edx = new w % (max - min)
0xBCB1F  8D 04 13              lea eax, [rbx+rdx]              ; return min + edx
0xBCB22  48 8B 5C 24 30        mov rbx, [rsp+0x30]
0xBCB27  48 83 C4 20           add rsp, 0x20
0xBCB2B  5F                    pop rdi
0xBCB2C  C3                    ret

; function 0x486B30: the state getter both call
0x486B30  48 8B 05 B9 6B 6A 01  mov rax, [rip+0x16A6BB9]       ; one global pointer, at 0x1B2D6F0
0x486B37  C3                    ret
