20D4440: mov qword [rsp+20h],r9
20D4445: push rbx
20D4446: push rdi
20D4447: push r12
20D4449: push r14
20D444B: sub rsp,0F8h
20D4452: cmp byte [83F1930D],0
20D4459: mov rbx,r9
20D445C: mov r14,r8
20D445F: mov rdi,rdx
20D4462: jne 820D44E3
20D4464: lea rcx,[83CD21C0]
20D446B: call 82F609B0
20D4470: lea rcx,[83CD2100]
20D4477: call 82F609B0
20D447C: lea rcx,[83CD4DE8]
20D4483: call 82F609B0
20D4488: lea rcx,[83D0E8F8]
20D448F: call 82F609B0
20D4494: lea rcx,[83D0E9B8]
20D449B: call 82F609B0
20D44A0: lea rcx,[83CD4EA0]
20D44A7: call 82F609B0
20D44AC: lea rcx,[83CF5190]
20D44B3: call 82F609B0
20D44B8: lea rcx,[83CAB660]
20D44BF: call 82F609B0
20D44C4: lea rcx,[83C96BA0]
20D44CB: call 82F609B0
20D44D0: lea rcx,[83CF1AB0]
20D44D7: call 82F609B0
20D44DC: mov byte [83F1930D],1
20D44E3: mov rcx,qword [83CF5190]
20D44EA: mov qword [rsp+0000000000000120h],rbp
20D44F2: mov qword [rsp+0000000000000128h],rsi
20D44FA: mov qword [rsp+0000000000000130h],r13
20D4502: mov qword [rsp+F0h],r15
20D450A: movaps xmmword [rsp+E0h],xmm6
20D4512: movaps xmmword [rsp+D0h],xmm7
20D451A: movaps xmmword [rsp+C0h],xmm8
20D4523: movaps xmmword [rsp+B0h],xmm9
20D452C: movaps xmmword [rsp+A0h],xmm10
20D4535: movaps xmmword [rsp+90h],xmm11
20D453E: movaps xmmword [rsp+80h],xmm12
20D4547: movaps xmmword [rsp+70h],xmm13
20D454D: movaps xmmword [rsp+60h],xmm14
20D4553: call 82F60C00
20D4558: mov rdx,qword [83CD2100]
20D455F: mov rcx,rax
20D4562: mov r12,rax
20D4565: mov qword [rsp+20h],rax
20D456A: call 80706CB0
20D456F: test rbx,rbx
20D4572: je 820D4A62
20D4578: mov r15,qword [rbx+28h]
20D457C: mov rbx,qword [83CF1AB0]
20D4583: mov qword [rsp+40h],r15
20D4588: cmp qword [rbx+38h],0
20D458D: jne 820D4597
20D458F: mov rcx,rbx
20D4592: call 82F657D0
20D4597: mov r8,qword [rbx+38h]
20D459B: lea rcx,[rsp+48h]
20D45A0: mov rdx,rdi
20D45A3: mov r8,qword [r8+8]
20D45A7: call 80462D10
20D45AC: mov edx,dword [rsp+50h]
20D45B0: cmp edx,0FFFFFFFFh
20D45B3: jle 820D49E8
20D45B9: movsd xmm13,mmword [83066280]
20D45C2: xor r10d,r10d
20D45C5: movsd xmm14,mmword [830643C0]
20D45CE: xor ebp,ebp
20D45D0: xor ebx,ebx
20D45D2: mov esi,0FFFFFFFFh
20D45D7: xorps xmm12,xmm12
20D45DB: xorps xmm11,xmm11
20D45DF: nop
20D45E0: test esi,esi
20D45E2: jns 820D45EF
20D45E4: mov r9,qword [rsp+48h]
20D45E9: movaps xmm7,xmm12
20D45ED: jmp 820D4611
20D45EF: cmp esi,edx
20D45F1: jae 820D4A68
20D45F7: mov r9,qword [rsp+48h]
20D45FC: movsxd rax,esi
20D45FF: mov rcx,qword [r9+rax*8]
20D4603: test rcx,rcx
20D4606: je 820D4A62
20D460C: movsd xmm7,mmword [rcx+30h]
20D4611: lea eax,[rsi+1]
20D4614: cmp eax,edx
20D4616: jge 820D463C
20D4618: lea eax,[rsi+1]
20D461B: cmp eax,edx
20D461D: jae 820D4A68
20D4623: movsxd rax,esi
20D4626: mov rcx,qword [r9+rax*8+8]
20D462B: test rcx,rcx
20D462E: je 820D4A62
20D4634: movsd xmm10,mmword [rcx+28h]
20D463A: jmp 820D4640
20D463C: movaps xmm10,xmm13
20D4640: test esi,esi
20D4642: jns 820D4649
20D4644: xor r8d,r8d
20D4647: jmp 820D4665
20D4649: cmp esi,edx
20D464B: jae 820D4A68
20D4651: movsxd rax,esi
20D4654: mov rcx,qword [r9+rax*8]
20D4658: test rcx,rcx
20D465B: je 820D4A62
20D4661: mov r8,qword [rcx+40h]
20D4665: mov qword [rsp+38h],r8
20D466A: lea eax,[rsi+1]
20D466D: cmp eax,edx
20D466F: jge 820D4698
20D4671: lea eax,[rsi+1]
20D4674: cmp eax,edx
20D4676: jae 820D4A68
20D467C: movsxd rax,esi
20D467F: mov rcx,qword [r9+rax*8+8]
20D4684: test rcx,rcx
20D4687: je 820D4A62
20D468D: mov rax,qword [rcx+48h]
20D4691: mov qword [rsp+28h],rax
20D4696: jmp 820D46A1
20D4698: mov qword [rsp+28h],0FFFFFFFFFFFFFFFFh
20D46A1: ucomisd xmm10,xmm13
20D46A6: jp 820D46AE
20D46A8: je 820D49E8
20D46AE: comisd xmm7,xmm11
20D46B3: movaps xmm0,xmm11
20D46B7: jb 820D46BD
20D46B9: movaps xmm11,xmm7
20D46BD: comisd xmm7,xmm0
20D46C1: mov rax,r8
20D46C4: cmovb rax,r10
20D46C8: mov qword [rsp+30h],rax
20D46CD: test r14,r14
20D46D0: je 820D4A62
20D46D6: cmp ebx,dword [r14+18h]
20D46DA: jge 820D4701
20D46DC: mov r8,qword [83CD4EA0]
20D46E3: mov edx,ebx
20D46E5: mov rcx,r14
20D46E8: call 80726570
20D46ED: test rax,rax
20D46F0: je 820D4A62
20D46F6: comisd xmm7,mmword [rax+10h]
20D46FB: jb 820D4701
20D46FD: inc ebx
20D46FF: jmp 820D46D6
20D4701: xor r12b,r12b
20D4704: xor r13d,r13d
20D4707: movaps xmm9,xmm12
20D470B: movaps xmm8,xmm10
20D470F: cmp ebx,dword [r14+18h]
20D4713: jge 820D481A
20D4719: mov r8,qword [83CD4EA0]
20D4720: mov edx,ebx
20D4722: mov rcx,r14
20D4725: call 80726570
20D472A: test rax,rax
20D472D: je 820D4A62
20D4733: movsd xmm0,mmword [rax+10h]
20D4738: comisd xmm0,xmm7
20D473C: jbe 820D481A
20D4742: mov r8,qword [83CD4EA0]
20D4749: mov edx,ebx
20D474B: mov rcx,r14
20D474E: call 80726570
20D4753: test rax,rax
20D4756: je 820D4A62
20D475C: comisd xmm10,mmword [rax+10h]
20D4762: jbe 820D481A
20D4768: mov r8,qword [83CD4EA0]
20D476F: mov edx,ebx
20D4771: mov rcx,r14
20D4774: call 80726570
20D4779: test rax,rax
20D477C: je 820D4A62
20D4782: mov r8,qword [83CD4EA0]
20D4789: mov edx,ebx
20D478B: movsd xmm8,mmword [rax+10h]
20D4791: mov rcx,r14
20D4794: call 80726570
20D4799: test rax,rax
20D479C: je 820D4A62
20D47A2: mov r8,qword [83CD4EA0]
20D47A9: mov edx,ebx
20D47AB: movss xmm6,dword [rax+18h]
20D47B0: mov rcx,r14
20D47B3: call 80726570
20D47B8: test rax,rax
20D47BB: je 820D4A62
20D47C1: mov r8,qword [83CD4EA0]
20D47C8: mov edx,ebx
20D47CA: mov r15,qword [rax+20h]
20D47CE: mov rcx,r14
20D47D1: call 80726570
20D47D6: test rax,rax
20D47D9: je 820D4A62
20D47DF: mov r8,qword [83CD4EA0]
20D47E6: mov edx,ebx
20D47E8: mov rdi,qword [rax+28h]
20D47EC: mov rcx,r14
20D47EF: call 80726570
20D47F4: test rax,rax
20D47F7: je 820D4A62
20D47FD: cvtps2pd xmm9,xmm6
20D4801: lea r13,[rdi+r15]
20D4805: mov r12b,1
20D4808: mov r15,qword [rsp+40h]
20D480D: inc ebx
20D480F: addsd xmm9,xmm8
20D4814: movsd xmm8,mmword [rax+10h]
20D481A: comisd xmm11,xmm12
20D481F: jbe 820D4856
20D4821: test r15,r15
20D4824: je 820D4A62
20D482A: nop word [rax+rax]
20D4830: mov eax,dword [r15+18h]
20D4834: dec eax
20D4836: cmp ebp,eax
20D4838: jge 820D4856
20D483A: mov r8,qword [83D0E9B8]
20D4841: mov edx,ebp
20D4843: mov rcx,r15
20D4846: call 80754670
20D484B: comisd xmm11,xmm0
20D4850: jbe 820D4856
20D4852: inc ebp
20D4854: jmp 820D4830
20D4856: movaps xmm6,xmm8
20D485A: subsd xmm6,xmm11
20D485F: comisd xmm6,xmm14
20D4864: jbe 820D490E
20D486A: mov rcx,qword [rsp+0000000000000138h]
20D4872: xor r8d,r8d
20D4875: movaps xmm1,xmm8
20D4879: call 820DA350
20D487E: mov rcx,qword [83C96BA0]
20D4885: mov r15d,eax
20D4888: call 82F60C00
20D488D: xor edx,edx
20D488F: mov rcx,rax
20D4892: mov rdi,rax
20D4895: call 80005570
20D489A: test rdi,rdi
20D489D: je 820D4A62
20D48A3: mov rax,qword [rsp+38h]
20D48A8: mov qword [rdi+20h],rax
20D48AC: movsd mmword [rdi+10h],xmm7
20D48B1: movsd mmword [rdi+18h],xmm6
20D48B6: mov dword [rdi+30h],ebp
20D48B9: mov dword [rdi+34h],r15d
20D48BD: test r12b,r12b
20D48C0: je 820D48E3
20D48C2: mov r8,qword [83CD4EA0]
20D48C9: lea edx,[rbx-1]
20D48CC: mov rcx,r14
20D48CF: call 80726570
20D48D4: test rax,rax
20D48D7: je 820D4A62
20D48DD: mov rax,qword [rax+20h]
20D48E1: jmp 820D48E8
20D48E3: mov rax,qword [rsp+28h]
20D48E8: sub rax,qword [rsp+30h]
20D48ED: mov rcx,qword [rsp+20h]
20D48F2: mov qword [rdi+28h],rax
20D48F6: test rcx,rcx
20D48F9: je 820D4A62
20D48FF: mov r8,qword [83CD21C0]
20D4906: mov rdx,rdi
20D4909: call 82C425F0
20D490E: test r12b,r12b
20D4911: je 820D49CB
20D4917: comisd xmm10,xmm9
20D491C: jbe 820D49CB
20D4922: movaps xmm6,xmm10
20D4926: subsd xmm6,xmm9
20D492B: comisd xmm6,xmm14
20D4930: jbe 820D49CB
20D4936: mov rcx,qword [rsp+0000000000000138h]
20D493E: xor r8d,r8d
20D4941: movaps xmm1,xmm9
20D4945: call 820DA350
20D494A: mov rcx,qword [rsp+0000000000000138h]
20D4952: xor r8d,r8d
20D4955: movaps xmm1,xmm10
20D4959: mov r15d,eax
20D495C: call 820DA350
20D4961: mov rcx,qword [83C96BA0]
20D4968: mov r12d,eax
20D496B: call 82F60C00
20D4970: xor edx,edx
20D4972: mov rcx,rax
20D4975: mov rdi,rax
20D4978: call 80005570
20D497D: test rdi,rdi
20D4980: je 820D4A62
20D4986: mov rax,qword [rsp+28h]
20D498B: sub rax,r13
20D498E: mov dword [rdi+34h],r12d
20D4992: mov r12,qword [rsp+20h]
20D4997: movsd mmword [rdi+10h],xmm9
20D499D: movsd mmword [rdi+18h],xmm6
20D49A2: mov dword [rdi+30h],r15d
20D49A6: mov qword [rdi+20h],r13
20D49AA: mov qword [rdi+28h],rax
20D49AE: test r12,r12
20D49B1: je 820D4A62
20D49B7: mov r8,qword [83CD21C0]
20D49BE: mov rdx,rdi
20D49C1: mov rcx,r12
20D49C4: call 82C425F0
20D49C9: jmp 820D49D0
20D49CB: mov r12,qword [rsp+20h]
20D49D0: mov edx,dword [rsp+50h]
20D49D4: inc esi
20D49D6: mov r15,qword [rsp+40h]
20D49DB: mov r10,qword [rsp+30h]
20D49E0: cmp esi,edx
20D49E2: jl 820D45E0
20D49E8: movaps xmm14,xmmword [rsp+60h]
20D49EE: mov rax,r12
20D49F1: movaps xmm13,xmmword [rsp+70h]
20D49F7: movaps xmm12,xmmword [rsp+80h]
20D4A00: movaps xmm11,xmmword [rsp+90h]
20D4A09: movaps xmm10,xmmword [rsp+A0h]
20D4A12: movaps xmm9,xmmword [rsp+B0h]
20D4A1B: movaps xmm8,xmmword [rsp+C0h]
20D4A24: movaps xmm7,xmmword [rsp+D0h]
20D4A2C: movaps xmm6,xmmword [rsp+E0h]
20D4A34: mov r15,qword [rsp+F0h]
20D4A3C: mov r13,qword [rsp+0000000000000130h]
20D4A44: mov rsi,qword [rsp+0000000000000128h]
20D4A4C: mov rbp,qword [rsp+0000000000000120h]
20D4A54: add rsp,0F8h
20D4A5B: pop r14
20D4A5D: pop r12
20D4A5F: pop rdi
20D4A60: pop rbx
20D4A61: ret
20D4A62: call 82F60C50
