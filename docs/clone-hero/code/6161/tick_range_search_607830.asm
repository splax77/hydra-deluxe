00607830: push   rbp
00607832: push   rsi
00607833: push   r12
00607835: push   r15
00607837: sub    rsp, 0x28
0060783b: cmp    qword ptr [r9 + 0x38], 0
00607840: mov    rsi, r9
00607843: mov    r12, r8
00607846: mov    rbp, rdx
00607849: mov    r15, rcx
0060784c: jne    0x180607869
0060784e: lea    rcx, [rip + 0x36f956b]                   ; [0x3d00dc0] metamethod:Method$System.ValueTuple<int, int>..ctor()
00607855: call   0x182f719d0
0060785a: cmp    qword ptr [rsi + 0x38], 0
0060785f: jne    0x180607869
00607861: mov    rcx, rsi
00607864: call   0x182f76a90
00607869: mov    qword ptr [rsp + 0x60], rdi
0060786e: cmp    rbp, r12
00607871: jg     0x180607a00
00607877: cmp    dword ptr [r15 + 8], 1
0060787c: jl     0x180607a00
00607882: mov    qword ptr [rsp + 0x50], rbx
00607887: mov    qword ptr [rsp + 0x20], r14
0060788c: mov    rax, qword ptr [rsi + 0x38]
00607890: mov    r14, qword ptr [r15]
00607893: mov    edi, dword ptr [r15 + 8]
00607897: mov    rcx, qword ptr [rax + 0x18]
0060789b: cmp    qword ptr [rcx + 0x38], 0
006078a0: jne    0x1806078a7
006078a2: call   0x182f76a90
006078a7: xor    ebx, ebx
006078a9: lea    r8d, [rdi - 1]
006078ad: cmp    ebx, r8d
006078b0: jge    0x1806078f7
006078b2: lea    eax, [r8 + rbx]
006078b6: cdq    
006078b7: sub    eax, edx
006078b9: sar    eax, 1
006078bb: cmp    eax, edi
006078bd: jae    0x180607a26
006078c3: movsxd rcx, eax
006078c6: mov    rdx, qword ptr [r14 + rcx*8]
006078ca: test   rdx, rdx
006078cd: je     0x180607a2c
006078d3: mov    rdx, qword ptr [rdx + 0x10]
006078d7: mov    ecx, eax
006078d9: cmp    rdx, rbp
006078dc: cmovl  ecx, r8d
006078e0: inc    eax
006078e2: cmp    rdx, rbp
006078e5: mov    r8d, ecx
006078e8: cmovl  ebx, eax
006078eb: cmp    ebx, ecx
006078ed: jl     0x1806078b2
006078ef: cmp    ebx, edi
006078f1: jae    0x180607a26
006078f7: movsxd rax, ebx
006078fa: mov    rcx, qword ptr [r14 + rax*8]
006078fe: test   rcx, rcx
00607901: je     0x180607a2c
00607907: cmp    qword ptr [rcx + 0x10], rbp
0060790b: mov    edi, 0xffffffff
00607910: cmovl  ebx, edi
00607913: cmp    ebx, -1
00607916: je     0x1806079e4
0060791c: mov    rax, qword ptr [rsi + 0x38]
00607920: mov    esi, dword ptr [r15 + 8]
00607924: mov    rcx, qword ptr [rax + 0x20]
00607928: cmp    qword ptr [rcx + 0x38], 0
0060792d: jne    0x180607934
0060792f: call   0x182f76a90
00607934: lea    r9d, [rsi - 1]
00607938: mov    r8d, ebx
0060793b: cmp    ebx, r9d
0060793e: jge    0x18060797b
00607940: lea    eax, [r8 + 1]
00607944: add    eax, r9d
00607947: cdq    
00607948: sub    eax, edx
0060794a: sar    eax, 1
0060794c: cmp    eax, esi
0060794e: jae    0x180607a26
00607954: movsxd rcx, eax
00607957: mov    rdx, qword ptr [r14 + rcx*8]
0060795b: test   rdx, rdx
0060795e: je     0x180607a2c
00607964: cmp    qword ptr [rdx + 0x10], r12
00607968: lea    ecx, [rax - 1]
0060796b: cmovle ecx, r9d
0060796f: cmovle r8d, eax
00607973: mov    r9d, ecx
00607976: cmp    r8d, ecx
00607979: jl     0x180607940
0060797b: cmp    r8d, esi
0060797e: jae    0x180607a26
00607984: movsxd rax, r8d
00607987: mov    rcx, qword ptr [r14 + rax*8]
0060798b: test   rcx, rcx
0060798e: je     0x180607a2c
00607994: cmp    qword ptr [rcx + 0x10], r12
00607998: cmovg  r8d, edi
0060799c: mov    r9, qword ptr [rip + 0x36f941d]          ; [0x3d00dc0] metamethod:Method$System.ValueTuple<int, int>..ctor()
006079a3: lea    rcx, [rsp + 0x58]
006079a8: mov    qword ptr [rsp + 0x58], 0
006079b1: cmp    r8d, -1
006079b5: je     0x1806079dd
006079b7: mov    edx, ebx
006079b9: call   0x180085e30                              ; UnityEngine.TerrainUtils.TerrainTileCoord$$.ctor
006079be: mov    rbx, qword ptr [rsp + 0x50]
006079c3: mov    r14, qword ptr [rsp + 0x20]
006079c8: mov    rax, qword ptr [rsp + 0x58]
006079cd: mov    rdi, qword ptr [rsp + 0x60]
006079d2: add    rsp, 0x28
006079d6: pop    r15
006079d8: pop    r12
006079da: pop    rsi
006079db: pop    rbp
006079dc: ret    
006079dd: mov    r8d, edi
006079e0: mov    edx, edi
006079e2: jmp    0x1806079b9
006079e4: mov    r9, qword ptr [rip + 0x36f93d5]          ; [0x3d00dc0] metamethod:Method$System.ValueTuple<int, int>..ctor()
006079eb: lea    rcx, [rsp + 0x58]
006079f0: mov    qword ptr [rsp + 0x58], 0
006079f9: mov    r8d, edi
006079fc: mov    edx, edi
006079fe: jmp    0x1806079b9
00607a00: mov    r9, qword ptr [rip + 0x36f93b9]          ; [0x3d00dc0] metamethod:Method$System.ValueTuple<int, int>..ctor()
00607a07: lea    rcx, [rsp + 0x58]
00607a0c: mov    edi, 0xffffffff
00607a11: mov    qword ptr [rsp + 0x58], 0
00607a1a: mov    r8d, edi
00607a1d: mov    edx, edi
00607a1f: call   0x180085e30                              ; UnityEngine.TerrainUtils.TerrainTileCoord$$.ctor
00607a24: jmp    0x1806079c8
00607a26: call   0x182f71c60
00607a2b: int3   
00607a2c: call   0x182f71c70
00607a31: int3   
00607a32: int3   
