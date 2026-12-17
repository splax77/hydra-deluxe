0196610: mov qword [rsp+20h],rbx
0196615: push rbp
0196616: lea rbp,[rsp-57h]
019661B: sub rsp,0D0h
0196622: cmp byte [83F0C90A],0
0196629: mov rbx,rcx
019662C: jne 8019664D
019662E: lea rcx,[83CA2818]
0196635: call 82F609B0
019663A: lea rcx,[83CBDFD0]
0196641: call 82F609B0
0196646: mov byte [83F0C90A],1
019664D: cmp byte [rbx+A8h],0
0196654: xorps xmm0,xmm0
0196657: movsd mmword [rbp+77h],xmm0
019665C: mov dword [rbp+67h],0
0196663: je 80196A79
0196669: mov qword [rsp+E8h],rdi
0196671: movaps xmmword [rsp+C0h],xmm6
0196679: movaps xmmword [rsp+B0h],xmm7
0196681: movaps xmmword [rsp+A0h],xmm8
019668A: movaps xmmword [rsp+90h],xmm9
0196693: movaps xmmword [rsp+80h],xmm10
019669C: movaps xmmword [rsp+70h],xmm11
01966A2: mov rcx,qword [rbx+20h]
01966A6: test rcx,rcx
01966A9: je 80196A8A
01966AF: xor edx,edx
01966B1: call 820F6230
01966B6: mov rcx,qword [rbx+A0h]
01966BD: movaps xmm6,xmm0
01966C0: test rcx,rcx
01966C3: je 80196A8A
01966C9: xor edx,edx
01966CB: call 82175A00
01966D0: cmp byte [rbx+94h],0
01966D7: subsd xmm0,xmm6
01966DB: movsd mmword [rbp+77h],xmm0
01966E0: jne 801966FB
01966E2: mov rdx,qword [83CBDFD0]
01966E9: lea rcx,[rbp+77h]
01966ED: mov rdi,qword [rbx+50h]
01966F1: xor r8d,r8d
01966F4: call 81B482D0
01966F9: jmp 80196730
01966FB: mov rax,qword [rbx+A0h]
0196702: test rax,rax
0196705: je 80196A8A
019670B: mov rcx,qword [rbx+28h]
019670F: test rcx,rcx
0196712: je 80196A8A
0196718: mov eax,dword [rax+34h]
019671B: xor edx,edx
019671D: sub eax,dword [rcx+34h]
0196720: lea rcx,[rbp+67h]
0196724: mov rdi,qword [rbx+50h]
0196728: mov dword [rbp+67h],eax
019672B: call 81B4F130
0196730: test rdi,rdi
0196733: je 80196A8A
0196739: mov r9,qword [rdi]
019673C: mov rdx,rax
019673F: mov rcx,rdi
0196742: mov r8,qword [r9+0000000000000560h]
0196749: call qword [r9+0000000000000558h]
0196750: mov rax,qword [rbx+A0h]
0196757: test rax,rax
019675A: je 80196A8A
0196760: mov rcx,qword [rbx+38h]
0196764: test rcx,rcx
0196767: je 80196A8A
019676D: subsd xmm6,mmword [rax+10h]
0196772: xorps xmm0,xmm0
0196775: xor r8d,r8d
0196778: divsd xmm6,mmword [rax+18h]
019677D: cvtsd2ss xmm0,xmm6
0196781: movss xmm6,dword [83063DBC]
0196789: movaps xmm1,xmm6
019678C: subss xmm1,xmm0
0196790: call 82936EB0
0196795: cmp byte [rbx+60h],0
0196799: xorps xmm7,xmm7
019679C: je 801968B5
01967A2: mov rcx,qword [rbx+28h]
01967A6: test rcx,rcx
01967A9: je 80196A8A
01967AF: movss xmm8,dword [rbx+64h]
01967B5: xor r9d,r9d
01967B8: movss xmm9,dword [rbx+68h]
01967BE: xor r8d,r8d
01967C1: movss xmm10,dword [rbx+6Ch]
01967C7: mov edx,1
01967CC: movss xmm11,dword [rbx+70h]
01967D2: mov rdi,qword [rbx+40h]
01967D6: movaps xmmword [rsp+60h],xmm12
01967DC: movss xmm12,dword [rbx+84h]
01967E5: movaps xmmword [rsp+50h],xmm13
01967EB: movss xmm13,dword [rbx+88h]
01967F4: movaps xmmword [rsp+40h],xmm14
01967FA: movss xmm14,dword [rbx+8Ch]
0196803: movaps xmmword [rsp+30h],xmm15
0196809: movss xmm15,dword [rbx+90h]
0196812: call 820DC130
0196817: comiss xmm7,xmm0
019681A: ja 80196826
019681C: comiss xmm0,xmm6
019681F: jbe 80196829
0196821: movaps xmm0,xmm6
0196824: jmp 80196829
0196826: xorps xmm0,xmm0
0196829: subss xmm8,xmm12
019682E: subss xmm9,xmm13
0196833: subss xmm10,xmm14
0196838: subss xmm11,xmm15
019683D: mulss xmm8,xmm0
0196842: mulss xmm9,xmm0
0196847: mulss xmm10,xmm0
019684C: addss xmm8,xmm12
0196851: movaps xmm12,xmmword [rsp+60h]
0196857: addss xmm9,xmm13
019685C: movaps xmm13,xmmword [rsp+50h]
0196862: mulss xmm11,xmm0
0196867: addss xmm10,xmm14
019686C: movaps xmm14,xmmword [rsp+40h]
0196872: addss xmm11,xmm15
0196877: movaps xmm15,xmmword [rsp+30h]
019687D: test rdi,rdi
0196880: je 80196A8A
0196886: mov rax,qword [rdi]
0196889: lea rdx,[rbp-59h]
019688D: mov rcx,rdi
0196890: movss dword [rbp-59h],xmm8
0196896: movss dword [rbp-55h],xmm9
019689C: movss dword [rbp-51h],xmm10
01968A2: mov r8,qword [rax+00000000000002B0h]
01968A9: movss dword [rbp-4Dh],xmm11
01968AF: call qword [rax+00000000000002A8h]
01968B5: movsd xmm0,mmword [830649F8]
01968BD: movsd xmm6,mmword [rbp+77h]
01968C2: comisd xmm0,xmm6
01968C6: jb 80196A40
01968CC: comiss xmm7,dword [rbx+9Ch]
01968D3: jbe 80196904
01968D5: mov rdx,qword [rbx+40h]
01968D9: test rdx,rdx
01968DC: je 80196A8A
01968E2: mov rax,qword [rdx]
01968E5: lea rcx,[rbp-59h]
01968E9: mov r8,qword [rax+00000000000002A0h]
01968F0: call qword [rax+0000000000000298h]
01968F6: movsd xmm6,mmword [rbp+77h]
01968FB: mov ecx,dword [rax+0Ch]
01968FE: mov dword [rbx+9Ch],ecx
0196904: mov rcx,qword [83CA2818]
019690B: cmp dword [rcx+E0h],0
0196912: jne 80196919
0196914: call 82F60CF0
0196919: cmp byte [83F0C980],0
0196920: cvtpd2ps xmm6,xmm6
0196924: subss xmm6,dword [83063F30]
019692C: jne 80196941
019692E: lea rcx,[83CA2768]
0196935: call 82F609B0
019693A: mov byte [83F0C980],1
0196941: mov rcx,qword [83CA2768]
0196948: cmp dword [rcx+E0h],0
019694F: jne 80196956
0196951: call 82F60CF0
0196956: xor r8d,r8d
0196959: xorps xmm1,xmm1
019695C: movaps xmm0,xmm6
019695F: call 81B51E20
0196964: movss dword [rbx+80h],xmm0
019696C: movss xmm1,dword [rbx+9Ch]
0196974: mov rcx,qword [rbx+40h]
0196978: movaps xmm0,xmm1
019697B: mulss xmm0,dword [rbx+74h]
0196980: movaps xmm2,xmm1
0196983: mulss xmm2,dword [rbx+78h]
0196988: movaps xmm3,xmm1
019698B: mulss xmm3,dword [rbx+7Ch]
0196990: mulss xmm1,dword [rbx+80h]
0196998: test rcx,rcx
019699B: je 80196A8A
01969A1: mov rax,qword [rcx]
01969A4: lea rdx,[rbp-59h]
01969A8: movss dword [rbp-59h],xmm0
01969AD: movss dword [rbp-55h],xmm2
01969B2: movss dword [rbp-51h],xmm3
01969B7: mov r8,qword [rax+00000000000002B0h]
01969BE: movss dword [rbp-4Dh],xmm1
01969C3: call qword [rax+00000000000002A8h]
01969C9: mov rcx,qword [rbx+50h]
01969CD: test rcx,rcx
01969D0: je 80196A8A
01969D6: mov rax,qword [rcx]
01969D9: lea rdx,[rbp-59h]
01969DD: movups xmm0,xmmword [rbx+74h]
01969E1: mov r8,qword [rax+00000000000002B0h]
01969E8: movaps xmmword [rbp-59h],xmm0
01969EC: call qword [rax+00000000000002A8h]
01969F2: mov rcx,qword [rbx+38h]
01969F6: test rcx,rcx
01969F9: je 80196A8A
01969FF: mov rax,qword [rcx]
0196A02: lea rdx,[rbp-59h]
0196A06: movups xmm0,xmmword [rbx+74h]
0196A0A: mov r8,qword [rax+00000000000002B0h]
0196A11: movaps xmmword [rbp-59h],xmm0
0196A15: call qword [rax+00000000000002A8h]
0196A1B: mov rcx,qword [rbx+48h]
0196A1F: test rcx,rcx
0196A22: je 80196A8A
0196A24: mov rax,qword [rcx]
0196A27: lea rdx,[rbp-59h]
0196A2B: movups xmm0,xmmword [rbx+74h]
0196A2F: mov r8,qword [rax+00000000000002B0h]
0196A36: movaps xmmword [rbp-59h],xmm0
0196A3A: call qword [rax+00000000000002A8h]
0196A40: movaps xmm10,xmmword [rsp+80h]
0196A49: movaps xmm9,xmmword [rsp+90h]
0196A52: movaps xmm8,xmmword [rsp+A0h]
0196A5B: movaps xmm7,xmmword [rsp+B0h]
0196A63: movaps xmm6,xmmword [rsp+C0h]
0196A6B: mov rdi,qword [rsp+E8h]
0196A73: movaps xmm11,xmmword [rsp+70h]
0196A79: mov rbx,qword [rsp+F8h]
0196A81: add rsp,0D0h
0196A88: pop rbp
0196A89: ret
0196A8A: call 82F60C50
