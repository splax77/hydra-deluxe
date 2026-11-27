00333620: mov    qword ptr [rsp + 8], rbx
00333625: push   rdi
00333626: sub    rsp, 0x20
0033362a: cmp    byte ptr [rip + 0x3bda712], 0            ; [0x3f0dd43] (bss)
00333631: mov    ebx, edx
00333633: mov    rdi, rcx
00333636: jne    0x18033364b
00333638: lea    rcx, [rip + 0x39696e1]                   ; [0x3c9cd20] metamethod:Method$System.Linq.Enumerable.Contains<ʷʴʼʴʴʷˁʵʺʴˁ>()
0033363f: call   0x182f609b0
00333644: mov    byte ptr [rip + 0x3bda6f8], 1            ; [0x3f0dd43] (bss)
0033364b: mov    r8, qword ptr [rip + 0x39696ce]          ; [0x3c9cd20] metamethod:Method$System.Linq.Enumerable.Contains<ʷʴʼʴʴʷˁʵʺʴˁ>()
00333652: mov    edx, ebx
00333654: mov    rcx, qword ptr [rdi + 0x10]
00333658: call   0x18047bf90                              ; System.Linq.Enumerable$$Contains<Int32Enum>
0033365d: mov    rbx, qword ptr [rsp + 0x30]
00333662: xor    al, 1
00333664: add    rsp, 0x20
00333668: pop    rdi
00333669: ret    
0033366a: int3   
