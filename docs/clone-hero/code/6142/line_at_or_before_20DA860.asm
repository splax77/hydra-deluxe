20DA860: mov qword [rsp+8],rbx
20DA865: mov qword [rsp+10h],rsi
20DA86A: push rdi
20DA86B: sub rsp,20h
20DA86F: cmp byte [83F192F0],0
20DA876: mov esi,r8d
20DA879: mov ebx,edx
20DA87B: mov rdi,rcx
20DA87E: jne 820DA893
20DA880: lea rcx,[83CD3300]
20DA887: call 82F609B0
20DA88C: mov byte [83F192F0],1
20DA893: sub ebx,1
20DA896: js 820DA8C0
20DA898: nop dword [rax+rax+00h]
20DA8A0: mov rcx,qword [rdi+18h]
20DA8A4: test rcx,rcx
20DA8A7: je 820DA8E7
20DA8A9: mov r8,qword [83CD3300]
20DA8B0: mov edx,ebx
20DA8B2: call 807452D0
20DA8B7: cmp eax,esi
20DA8B9: jle 820DA8D5
20DA8BB: sub ebx,1
20DA8BE: jns 820DA8A0
20DA8C0: mov eax,0FFFFFFFFh
20DA8C5: mov rbx,qword [rsp+30h]
20DA8CA: mov rsi,qword [rsp+38h]
20DA8CF: add rsp,20h
20DA8D3: pop rdi
20DA8D4: ret
20DA8D5: mov rsi,qword [rsp+38h]
20DA8DA: mov eax,ebx
20DA8DC: mov rbx,qword [rsp+30h]
20DA8E1: add rsp,20h
20DA8E5: pop rdi
20DA8E6: ret
20DA8E7: call 82F60C50
