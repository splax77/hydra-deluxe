0195100: push rbx
0195102: push rbp
0195103: push rsi
0195104: push rdi
0195105: push r14
0195107: sub rsp,20h
019510B: cmp qword [rcx+20h],0
0195110: mov r14,rdx
0195113: mov rbx,rcx
0195116: jne 80195139
0195118: mov rdx,qword [rcx+58h]
019511C: test rdx,rdx
019511F: je 801951E8
0195125: mov rdx,qword [rdx+0000000000000120h]
019512C: mov qword [rcx+20h],rdx
0195130: add rcx,20h
0195134: call 82F5FC00
0195139: cmp qword [rbx+28h],0
019513E: jne 80195161
0195140: mov rdx,qword [rbx+20h]
0195144: test rdx,rdx
0195147: je 801951E8
019514D: mov rdx,qword [rdx+00000000000001D8h]
0195154: lea rcx,[rbx+28h]
0195158: mov qword [rbx+28h],rdx
019515C: call 82F5FC00
0195161: mov rcx,qword [rbx+40h]
0195165: test rcx,rcx
0195168: je 801951E8
019516A: mov rsi,qword [rbx+38h]
019516E: xor r8d,r8d
0195171: mov rdi,qword [rbx+48h]
0195175: mov dl,1
0195177: mov rbp,qword [rbx+50h]
019517B: call 82877D00
0195180: test rbp,rbp
0195183: je 801951E8
0195185: xor r8d,r8d
0195188: mov dl,1
019518A: mov rcx,rbp
019518D: call 82877D00
0195192: test rdi,rdi
0195195: je 801951E8
0195197: xor r8d,r8d
019519A: mov dl,1
019519C: mov rcx,rdi
019519F: call 82877D00
01951A4: test rsi,rsi
01951A7: je 801951E8
01951A9: xor r8d,r8d
01951AC: mov dl,1
01951AE: mov rcx,rsi
01951B1: call 82877D00
01951B6: lea rcx,[rbx+A0h]
01951BD: mov byte [rbx+A8h],1
01951C4: mov rdx,r14
01951C7: mov qword [rbx+A0h],r14
01951CE: call 82F5FC00
01951D3: mov dword [rbx+9Ch],0BF800000h
01951DD: add rsp,20h
01951E1: pop r14
01951E3: pop rdi
01951E4: pop rsi
01951E5: pop rbp
01951E6: pop rbx
01951E7: ret
01951E8: call 82F60C50
