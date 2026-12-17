20DB6F0: mov qword [rsp+8],rbx
20DB6F5: mov qword [rsp+10h],rsi
20DB6FA: push rdi
20DB6FB: sub rsp,20h
20DB6FF: cmp byte [83F192EF],0
20DB706: mov esi,r8d
20DB709: mov ebx,edx
20DB70B: mov rdi,rcx
20DB70E: jne 820DB723
20DB710: lea rcx,[83CD3300]
20DB717: call 82F609B0
20DB71C: mov byte [83F192EF],1
20DB723: cmp ebx,dword [rdi+38h]
20DB726: jg 820DB752
20DB728: nop dword [rax+rax+00h]
20DB730: mov rcx,qword [rdi+18h]
20DB734: test rcx,rcx
20DB737: je 820DB779
20DB739: mov r8,qword [83CD3300]
20DB740: mov edx,ebx
20DB742: call 807452D0
20DB747: cmp eax,esi
20DB749: jle 820DB767
20DB74B: inc ebx
20DB74D: cmp ebx,dword [rdi+38h]
20DB750: jle 820DB730
20DB752: mov eax,0FFFFFFFFh
20DB757: mov rbx,qword [rsp+30h]
20DB75C: mov rsi,qword [rsp+38h]
20DB761: add rsp,20h
20DB765: pop rdi
20DB766: ret
20DB767: mov rsi,qword [rsp+38h]
20DB76C: mov eax,ebx
20DB76E: mov rbx,qword [rsp+30h]
20DB773: add rsp,20h
20DB777: pop rdi
20DB778: ret
20DB779: call 82F60C50
