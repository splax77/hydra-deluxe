20DC130: push rbx
20DC132: push rbp
20DC133: push rsi
20DC134: push rdi
20DC135: sub rsp,58h
20DC139: cmp byte [83F192E6],0
20DC140: movzx ebp,r8b
20DC144: mov edi,edx
20DC146: mov rbx,rcx
20DC149: jne 820DC16A
20DC14B: lea rcx,[83D0E8F8]
20DC152: call 82F609B0
20DC157: lea rcx,[83D0E9B8]
20DC15E: call 82F609B0
20DC163: mov byte [83F192E6],1
20DC16A: mov edx,dword [rbx+3Ch]
20DC16D: xor r9d,r9d
20DC170: movaps xmmword [rsp+40h],xmm6
20DC175: mov r8d,edi
20DC178: movaps xmmword [rsp+30h],xmm7
20DC17D: mov rcx,rbx
20DC180: movaps xmmword [rsp+20h],xmm8
20DC186: call 820DA860
20DC18B: mov edx,dword [rbx+3Ch]
20DC18E: xor r9d,r9d
20DC191: mov r8d,edi
20DC194: mov rcx,rbx
20DC197: mov esi,eax
20DC199: call 820DB6F0
20DC19E: mov edi,eax
20DC1A0: cmp esi,0FFFFFFFFh
20DC1A3: jne 820DC1AD
20DC1A5: cmp eax,esi
20DC1A7: je 820DC383
20DC1AD: mov rcx,qword [rbx+10h]
20DC1B1: test rcx,rcx
20DC1B4: je 820DC388
20DC1BA: cmp esi,0FFFFFFFFh
20DC1BD: je 820DC1D5
20DC1BF: mov r8,qword [83D0E9B8]
20DC1C6: mov edx,esi
20DC1C8: call 80754670
20DC1CD: movaps xmm7,xmm0
20DC1D0: jmp 820DC26C
20DC1D5: cmp dword [rcx+18h],2
20DC1D9: jl 820DC383
20DC1DF: test rcx,rcx
20DC1E2: je 820DC388
20DC1E8: mov r8,qword [83D0E9B8]
20DC1EF: xor edx,edx
20DC1F1: movsd xmm6,mmword [rbx+40h]
20DC1F6: call 80754670
20DC1FB: comisd xmm0,xmm6
20DC1FF: jbe 820DC383
20DC205: mov rcx,qword [rbx+10h]
20DC209: test rcx,rcx
20DC20C: je 820DC388
20DC212: mov r8,qword [83D0E9B8]
20DC219: xor edx,edx
20DC21B: call 80754670
20DC220: mov rcx,qword [rbx+10h]
20DC224: movaps xmm6,xmm0
20DC227: test rcx,rcx
20DC22A: je 820DC388
20DC230: mov r8,qword [83D0E9B8]
20DC237: mov edx,1
20DC23C: call 80754670
20DC241: mov rcx,qword [rbx+10h]
20DC245: movaps xmm8,xmm0
20DC249: test rcx,rcx
20DC24C: je 820DC388
20DC252: mov r8,qword [83D0E9B8]
20DC259: xor edx,edx
20DC25B: call 80754670
20DC260: subsd xmm6,xmm8
20DC265: movaps xmm7,xmm0
20DC268: subsd xmm7,xmm6
20DC26C: mov rax,qword [rbx+10h]
20DC270: test rax,rax
20DC273: je 820DC388
20DC279: cmp edi,0FFFFFFFFh
20DC27C: je 820DC297
20DC27E: mov r8,qword [83D0E9B8]
20DC285: mov edx,edi
20DC287: mov rcx,rax
20DC28A: call 80754670
20DC28F: movaps xmm2,xmm0
20DC292: jmp 820DC330
20DC297: cmp dword [rax+18h],2
20DC29B: jl 820DC383
20DC2A1: mov rcx,rax
20DC2A4: test rax,rax
20DC2A7: je 820DC388
20DC2AD: mov r8,qword [83D0E9B8]
20DC2B4: mov edx,dword [rbx+38h]
20DC2B7: movsd xmm6,mmword [rbx+40h]
20DC2BC: call 80754670
20DC2C1: comisd xmm6,xmm0
20DC2C5: jbe 820DC383
20DC2CB: mov rcx,qword [rbx+10h]
20DC2CF: test rcx,rcx
20DC2D2: je 820DC388
20DC2D8: mov r8,qword [83D0E9B8]
20DC2DF: mov edx,dword [rbx+38h]
20DC2E2: call 80754670
20DC2E7: mov rcx,qword [rbx+10h]
20DC2EB: movaps xmm6,xmm0
20DC2EE: test rcx,rcx
20DC2F1: je 820DC388
20DC2F7: mov edx,dword [rbx+38h]
20DC2FA: mov r8,qword [83D0E9B8]
20DC301: dec edx
20DC303: call 80754670
20DC308: mov rcx,qword [rbx+10h]
20DC30C: movaps xmm8,xmm0
20DC310: test rcx,rcx
20DC313: je 820DC388
20DC315: mov r8,qword [83D0E9B8]
20DC31C: mov edx,dword [rbx+38h]
20DC31F: call 80754670
20DC324: subsd xmm6,xmm8
20DC329: movaps xmm2,xmm0
20DC32C: addsd xmm2,xmm6
20DC330: movsd xmm0,mmword [rbx+40h]
20DC335: movaps xmm1,xmm2
20DC338: subsd xmm1,xmm7
20DC33C: test bpl,bpl
20DC33F: jne 820DC347
20DC341: subsd xmm0,xmm7
20DC345: jmp 820DC362
20DC347: mulsd xmm1,mmword [83063FB0]
20DC34F: subsd xmm2,xmm0
20DC353: subsd xmm0,xmm7
20DC357: minsd xmm2,xmm0
20DC35B: movaps xmm0,xmm1
20DC35E: subsd xmm0,xmm2
20DC362: divsd xmm0,xmm1
20DC366: cvtsd2ss xmm0,xmm0
20DC36A: movaps xmm8,xmmword [rsp+20h]
20DC370: movaps xmm7,xmmword [rsp+30h]
20DC375: movaps xmm6,xmmword [rsp+40h]
20DC37A: add rsp,58h
20DC37E: pop rdi
20DC37F: pop rsi
20DC380: pop rbp
20DC381: pop rbx
20DC382: ret
20DC383: xorps xmm0,xmm0
20DC386: jmp 820DC36A
20DC388: call 82F60C50
