20F32E0: push rbx
20F32E2: sub rsp,40h
20F32E6: cmp byte [83F193C4],0
20F32ED: mov rbx,rcx
20F32F0: jne 820F3329
20F32F2: lea rcx,[83CD2340]
20F32F9: call 82F609B0
20F32FE: lea rcx,[83CD2400]
20F3305: call 82F609B0
20F330A: lea rcx,[83D0ECA0]
20F3311: call 82F609B0
20F3316: lea rcx,[83C92F78]
20F331D: call 82F609B0
20F3322: mov byte [83F193C4],1
20F3329: xorps xmm0,xmm0
20F332C: comisd xmm0,mmword [rbx+0000000000000100h]
20F3334: ja 820F34C6
20F333A: mov rax,qword [rbx+0000000000000210h]
20F3341: test rax,rax
20F3344: je 820F34EB
20F334A: mov eax,dword [rax+18h]
20F334D: cmp dword [rbx+0000000000000178h],eax
20F3353: jge 820F34C6
20F3359: mov r8,qword [83CD2400]
20F3360: mov edx,dword [rbx+0000000000000178h]
20F3366: mov rcx,qword [rbx+0000000000000210h]
20F336D: call 80726570
20F3372: lea rcx,[rbx+0000000000000158h]
20F3379: mov qword [rbx+0000000000000158h],rax
20F3380: mov rdx,rax
20F3383: call 82F5FC00
20F3388: mov rax,qword [rbx+0000000000000158h]
20F338F: test rax,rax
20F3392: je 820F34EB
20F3398: movsd xmm0,mmword [rax+10h]
20F339D: comisd xmm0,mmword [rbx+0000000000000100h]
20F33A5: ja 820F34C6
20F33AB: movaps xmmword [rsp+30h],xmm6
20F33B0: movaps xmmword [rsp+20h],xmm7
20F33B5: xor edx,edx
20F33B7: mov rcx,rax
20F33BA: call 82175A00
20F33BF: mov rcx,qword [83C92F78]
20F33C6: movaps xmm6,xmm0
20F33C9: movsd xmm7,mmword [rbx+30h]
20F33CE: cmp dword [rcx+E0h],0
20F33D5: jne 820F33DC
20F33D7: call 82F60CF0
20F33DC: subsd xmm6,xmm7
20F33E0: xor r8d,r8d
20F33E3: mov edx,1
20F33E8: movaps xmm0,xmm6
20F33EB: call 80F96990
20F33F0: cmp byte [rbx+0000000000000154h],0
20F33F7: movaps xmm7,xmmword [rsp+20h]
20F33FC: movaps xmm6,xmmword [rsp+30h]
20F3401: je 820F344E
20F3403: movsd xmm1,mmword [rbx+0000000000000100h]
20F340B: comisd xmm1,xmm0
20F340F: jb 820F3441
20F3411: mov r8,qword [rbx+00000000000001A0h]
20F3418: mov byte [rbx+0000000000000154h],0
20F341F: test r8,r8
20F3422: je 820F3435
20F3424: mov rdx,qword [83D0ECA0]
20F342B: mov ecx,8
20F3430: call 82C42550
20F3435: inc dword [rbx+0000000000000178h]
20F343B: add rsp,40h
20F343F: pop rbx
20F3440: ret
20F3441: cmp byte [rbx+0000000000000154h],0
20F3448: jne 820F34C6
20F344E: mov qword [rsp+50h],rdi
20F3453: mov rdi,qword [rbx+00000000000001A0h]
20F345A: mov byte [rbx+0000000000000154h],1
20F3461: test rdi,rdi
20F3464: je 820F34C1
20F3466: mov r10,qword [rdi]
20F3469: xor eax,eax
20F346B: mov rbx,qword [rbx+0000000000000158h]
20F3472: mov r9,qword [83D0ECA0]
20F3479: movzx edx,word [r10+000000000000012Eh]
20F3481: cmp ax,dx
20F3484: jae 820F34A4
20F3486: mov r8,qword [r10+B0h]
20F348D: xor ecx,ecx
20F348F: nop
20F3490: movzx eax,cx
20F3493: add rax,rax
20F3496: cmp qword [r8+rax*8],r9
20F349A: je 820F34CC
20F349C: inc cx
20F349F: cmp cx,dx
20F34A2: jb 820F3490
20F34A4: mov r8d,6
20F34AA: mov rdx,r9
20F34AD: mov rcx,rdi
20F34B0: call 82F65070
20F34B5: mov r8,qword [rax+8]
20F34B9: mov rdx,rbx
20F34BC: mov rcx,rdi
20F34BF: call qword [rax]
20F34C1: mov rdi,qword [rsp+50h]
20F34C6: add rsp,40h
20F34CA: pop rbx
20F34CB: ret
20F34CC: movzx ecx,cx
20F34CF: add rcx,rcx
20F34D2: mov eax,dword [r8+rcx*8+8]
20F34D7: add eax,6
20F34DA: cdqe
20F34DC: shl rax,4
20F34E0: add rax,138h
20F34E6: add rax,r10
20F34E9: jmp 820F34B5
20F34EB: call 82F60C50
