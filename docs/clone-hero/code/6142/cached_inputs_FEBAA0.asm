00febaa0: movsd  xmm0, qword ptr [rcx + 0x38]
00febaa5: ucomisd xmm0, xmm1
00febaa9: jp     0x180febabe
00febaab: jne    0x180febabe
00febaad: movsd  xmm0, qword ptr [rcx + 0x28]
00febab2: mov    eax, dword ptr [rcx + 0x30]
00febab5: movsd  qword ptr [r8], xmm0
00febaba: mov    dword ptr [r8 + 8], eax
00febabe: ret    
00febabf: int3   
