20DA350: mov qword [rsp+8],rbx
20DA355: push rdi
20DA356: sub rsp,30h
20DA35A: cmp byte [83F192DE],0
20DA361: mov rdi,rcx
20DA364: movaps xmmword [rsp+20h],xmm6
20DA369: movaps xmm6,xmm1
20DA36C: jne 820DA381
20DA36E: lea rcx,[83D0E9B8]
20DA375: call 82F609B0
20DA37A: mov byte [83F192DE],1
20DA381: mov ebx,dword [rdi+34h]
20DA384: cmp ebx,dword [rdi+30h]
20DA387: jge 820DA3B4
20DA389: nop dword [rax+00h]
20DA390: mov rcx,qword [rdi+28h]
20DA394: test rcx,rcx
20DA397: je 820DA3C6
20DA399: mov r8,qword [83D0E9B8]
20DA3A0: mov edx,ebx
20DA3A2: call 80754670
20DA3A7: comisd xmm6,xmm0
20DA3AB: jb 820DA3B4
20DA3AD: inc ebx
20DA3AF: cmp ebx,dword [rdi+30h]
20DA3B2: jl 820DA390
20DA3B4: movaps xmm6,xmmword [rsp+20h]
20DA3B9: mov eax,ebx
20DA3BB: mov rbx,qword [rsp+40h]
20DA3C0: add rsp,30h
20DA3C4: pop rdi
20DA3C5: ret
20DA3C6: call 82F60C50
