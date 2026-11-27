01167f90: mov    qword ptr [rsp + 8], rbx
01167f95: push   rdi
01167f96: sub    rsp, 0x30
01167f9a: mov    rbx, rcx
01167f9d: movaps xmmword ptr [rsp + 0x20], xmm6
01167fa2: mov    rcx, qword ptr [rcx + 0x88]
01167fa9: mov    rdi, r8
01167fac: movaps xmm6, xmm1
01167faf: test   rcx, rcx
01167fb2: je     0x181168069
01167fb8: mov    rcx, qword ptr [rcx + 0x10]
01167fbc: test   rcx, rcx
01167fbf: je     0x181168069
01167fc5: mov    rcx, qword ptr [rcx + 0x48]
01167fc9: xor    edx, edx
01167fcb: call   0x18210bf30                              ; ʽʾʺʼʶʺʻʹʹʵʵ$$ʴˁʺʸʲʶʸʵʹʹʿ
01167fd0: test   al, al
01167fd2: jne    0x18116802b
01167fd4: mov    rcx, qword ptr [rbx + 0x88]
01167fdb: test   rcx, rcx
01167fde: je     0x181168069
01167fe4: xor    edx, edx
01167fe6: call   0x180337720                              ; ˁʻʽʷʽʻʾʵʷˀʶ$$ʿʹʲʸʻʻʼʵʸʵˀ
01167feb: test   al, al
01167fed: jne    0x18116802b
01167fef: mov    rcx, qword ptr [rbx + 0x88]
01167ff6: xor    edx, edx
01167ff8: call   0x18013f8e0                              ; ʳʼʽʼˀʴʽʵʵʳʵ$$ˀʾʻʷʿʿʶʵʻʲʷ
01167ffd: mov    rdx, qword ptr [rbx]
01168000: mov    r8, rdi
01168003: movaps xmm1, xmm6
01168006: mov    rcx, rbx
01168009: test   al, al
0116800b: jne    0x18116801c
0116800d: mov    r9, qword ptr [rdx + 0x490]
01168014: call   qword ptr [rdx + 0x488]
0116801a: jmp    0x181168044
0116801c: mov    r9, qword ptr [rdx + 0x480]
01168023: call   qword ptr [rdx + 0x478]
01168029: jmp    0x181168044
0116802b: mov    rax, qword ptr [rbx]
0116802e: mov    r8, rdi
01168031: movaps xmm1, xmm6
01168034: mov    rcx, rbx
01168037: mov    r9, qword ptr [rax + 0x470]
0116803e: call   qword ptr [rax + 0x468]
01168044: movsd  xmm0, qword ptr [rdi]
01168048: mov    eax, dword ptr [rdi + 8]
0116804b: movaps xmm6, xmmword ptr [rsp + 0x20]
01168050: movsd  qword ptr [rbx + 0x208], xmm0
01168058: mov    dword ptr [rbx + 0x210], eax
0116805e: mov    rbx, qword ptr [rsp + 0x40]
01168063: add    rsp, 0x30
01168067: pop    rdi
01168068: ret    
01168069: call   0x182f60c50
0116806e: int3   
0116806f: int3   
