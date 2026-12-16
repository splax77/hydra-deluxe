20DC060: mov qword [rsp+8],rbx
20DC065: push rdi
20DC066: sub rsp,30h
20DC06A: cmp byte [83F192E2],0
20DC071: mov rdi,rdx
20DC074: movaps xmmword [rsp+20h],xmm6
20DC079: mov rbx,rcx
20DC07C: movaps xmm6,xmm2
20DC07F: jne 820DC0A0
20DC081: lea rcx,[83D0E9B8]
20DC088: call 82F609B0
20DC08D: lea rcx,[83CA0A28]
20DC094: call 82F609B0
20DC099: mov byte [83F192E2],1
20DC0A0: mov eax,dword [rbx+30h]
20DC0A3: movsd mmword [rbx+40h],xmm6
20DC0A8: cmp dword [rbx+34h],eax
20DC0AB: jg 820DC0DA
20DC0AD: nop dword [rax]
20DC0B0: mov rcx,qword [rbx+20h]
20DC0B4: test rcx,rcx
20DC0B7: je 820DC11D
20DC0B9: mov r8,qword [83CA0A28]
20DC0C0: mov edx,dword [rbx+34h]
20DC0C3: call 80726570
20DC0C8: cmp rdi,rax
20DC0CB: jle 820DC0DA
20DC0CD: mov eax,dword [rbx+34h]
20DC0D0: inc eax
20DC0D2: mov dword [rbx+34h],eax
20DC0D5: cmp eax,dword [rbx+30h]
20DC0D8: jle 820DC0B0
20DC0DA: mov eax,dword [rbx+38h]
20DC0DD: cmp dword [rbx+3Ch],eax
20DC0E0: jg 820DC10D
20DC0E2: mov rcx,qword [rbx+10h]
20DC0E6: test rcx,rcx
20DC0E9: je 820DC11D
20DC0EB: mov r8,qword [83D0E9B8]
20DC0F2: mov edx,dword [rbx+3Ch]
20DC0F5: call 80754670
20DC0FA: comisd xmm6,xmm0
20DC0FE: jbe 820DC10D
20DC100: mov eax,dword [rbx+3Ch]
20DC103: inc eax
20DC105: mov dword [rbx+3Ch],eax
20DC108: cmp eax,dword [rbx+38h]
20DC10B: jle 820DC0E2
20DC10D: mov rbx,qword [rsp+40h]
20DC112: movaps xmm6,xmmword [rsp+20h]
20DC117: add rsp,30h
20DC11B: pop rdi
20DC11C: ret
20DC11D: call 82F60C50
