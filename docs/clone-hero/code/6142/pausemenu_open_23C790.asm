0023c790: mov    qword ptr [rsp + 8], rbx
0023c795: push   rdi
0023c796: sub    rsp, 0x20
0023c79a: xor    edx, edx
0023c79c: mov    rdi, rcx
0023c79f: call   0x1801d66b0                              ; BaseMenu$$ʽʵʹʴˀʼˁʼʶˀʼ
0023c7a4: mov    rcx, qword ptr [rdi + 0x140]
0023c7ab: test   rcx, rcx
0023c7ae: je     0x18023c83d
0023c7b4: xor    edx, edx
0023c7b6: call   0x180301a10                              ; SongDetails$$ʻʵʷʶʻʿʲʲˀʴˀ
0023c7bb: mov    rcx, qword ptr [rdi + 0x1b8]
0023c7c2: test   rcx, rcx
0023c7c5: je     0x18023c83d
0023c7c7: xor    r8d, r8d
0023c7ca: mov    dl, 1
0023c7cc: call   0x1802fc050                              ; CanvasFader$$ʼʷʳʷʲʻʲʹˀʾʷ
0023c7d1: mov    rcx, qword ptr [rdi + 0x1b0]
0023c7d8: test   rcx, rcx
0023c7db: je     0x18023c83d
0023c7dd: xor    r8d, r8d
0023c7e0: xorps  xmm1, xmm1
0023c7e3: call   0x1802fc4e0                              ; CanvasFader$$ˀʵʶʿʵʿʸʾʹʺʿ
0023c7e8: xor    r8d, r8d
0023c7eb: xor    edx, edx
0023c7ed: mov    rcx, rdi
0023c7f0: call   0x1801d53f0                              ; BaseMenu$$ʴʹʾʷʾʻʿʼʳʵʸ
0023c7f5: mov    rdi, qword ptr [rdi + 0x1c0]
0023c7fc: test   rdi, rdi
0023c7ff: je     0x18023c83d
0023c801: xor    ebx, ebx
0023c803: xor    eax, eax
0023c805: cmp    eax, dword ptr [rdi + 0x18]
0023c808: jge    0x18023c82c
0023c80a: cmp    ebx, dword ptr [rdi + 0x18]
0023c80d: jae    0x18023c837
0023c80f: movsxd rax, ebx
0023c812: mov    rcx, qword ptr [rdi + rax*8 + 0x20]
0023c817: test   rcx, rcx
0023c81a: je     0x18023c83d
0023c81c: xor    r8d, r8d
0023c81f: xor    edx, edx
0023c821: call   0x18287aee0                              ; UnityEngine.GameObject$$SetActive
0023c826: inc    ebx
0023c828: mov    eax, ebx
0023c82a: jmp    0x18023c805
0023c82c: mov    rbx, qword ptr [rsp + 0x30]
0023c831: add    rsp, 0x20
0023c835: pop    rdi
0023c836: ret    
0023c837: call   0x182f60c40
0023c83c: int3   
0023c83d: call   0x182f60c50
0023c842: int3   
0023c843: int3   
