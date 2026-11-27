00209a70: mov    qword ptr [rsp + 8], rbx
00209a75: mov    qword ptr [rsp + 0x10], rsi
00209a7a: push   rdi
00209a7b: sub    rsp, 0x20
00209a7f: mov    rsi, rdx
00209a82: mov    rdi, rcx
00209a85: test   rdx, rdx
00209a88: je     0x180209c64
00209a8e: mov    rax, qword ptr [rcx + 0x120]
00209a95: test   rax, rax
00209a98: je     0x180209c64
00209a9e: mov    eax, dword ptr [rax + 0x88]
00209aa4: cmp    dword ptr [rdx + 0x20], eax
00209aa7: jge    0x180209ad3
00209aa9: mov    rbx, qword ptr [rcx + 0x120]
00209ab0: xor    edx, edx
00209ab2: call   0x182877cc0                              ; UnityEngine.Behaviour$$get_isActiveAndEnabled
00209ab7: mov    r10, qword ptr [rbx]
00209aba: xor    al, 1
00209abc: xor    r8d, r8d
00209abf: movzx  edx, al
00209ac2: mov    rcx, rbx
00209ac5: mov    r9, qword ptr [r10 + 0x280]
00209acc: call   qword ptr [r10 + 0x278]
00209ad3: mov    rax, qword ptr [rdi + 0x120]
00209ada: test   rax, rax
00209add: je     0x180209c64
00209ae3: cmp    byte ptr [rax + 0x42], 0
00209ae7: jne    0x180209b06
00209ae9: mov    rcx, qword ptr [rax + 0x68]
00209aed: cmp    qword ptr [rsi + 0x18], rcx
00209af1: jge    0x180209b06
00209af3: mov    rcx, rax
00209af6: mov    rax, qword ptr [rax]
00209af9: mov    rdx, qword ptr [rax + 0x220]
00209b00: call   qword ptr [rax + 0x218]
00209b06: mov    rax, qword ptr [rdi + 0x120]
00209b0d: test   rax, rax
00209b10: je     0x180209c64
00209b16: cmp    byte ptr [rax + 0x42], 0
00209b1a: je     0x180209b36
00209b1c: cmp    qword ptr [rsi + 0x18], 0
00209b21: jg     0x180209b36
00209b23: mov    rcx, rax
00209b26: mov    rax, qword ptr [rax]
00209b29: mov    rdx, qword ptr [rax + 0x2b0]
00209b30: call   qword ptr [rax + 0x2a8]
00209b36: mov    rcx, qword ptr [rdi + 0x120]
00209b3d: test   rcx, rcx
00209b40: je     0x180209c64
00209b46: mov    eax, dword ptr [rsi + 0x20]
00209b49: mov    dword ptr [rcx + 0x88], eax
00209b4f: mov    rcx, qword ptr [rdi + 0x120]
00209b56: test   rcx, rcx
00209b59: je     0x180209c64
00209b5f: mov    eax, dword ptr [rsi + 0x14]
00209b62: mov    dword ptr [rcx + 0x94], eax
00209b68: mov    rcx, qword ptr [rdi + 0x120]
00209b6f: test   rcx, rcx
00209b72: je     0x180209c64
00209b78: mov    eax, dword ptr [rsi + 0x28]
00209b7b: mov    dword ptr [rcx + 0xa4], eax
00209b81: mov    rcx, qword ptr [rdi + 0x120]
00209b88: test   rcx, rcx
00209b8b: je     0x180209c64
00209b91: movzx  eax, byte ptr [rsi + 0x2c]
00209b95: mov    byte ptr [rcx + 0xa8], al
00209b9b: mov    rcx, qword ptr [rdi + 0x120]
00209ba2: test   rcx, rcx
00209ba5: je     0x180209c64
00209bab: mov    rax, qword ptr [rsi + 0x18]
00209baf: mov    qword ptr [rcx + 0x68], rax
00209bb3: mov    rax, qword ptr [rdi + 0x120]
00209bba: test   rax, rax
00209bbd: je     0x180209c64
00209bc3: cmp    dword ptr [rax + 0x88], 0
00209bca: mov    rdx, qword ptr [rdi + 0x120]
00209bd1: setg   al
00209bd4: mov    byte ptr [rdi + 0x111], al
00209bda: test   rdx, rdx
00209bdd: je     0x180209c64
00209be3: mov    rcx, qword ptr [rdi + 0x38]
00209be7: test   rcx, rcx
00209bea: je     0x180209c64
00209bec: mov    edx, dword ptr [rdx + 0x88]
00209bf2: xor    r8d, r8d
00209bf5: call   0x1801a88f0                              ; ComboColor$$ʳʽʲʵʹʻˀʷʸʸʶ
00209bfa: mov    rcx, qword ptr [rdi + 0x120]
00209c01: test   rcx, rcx
00209c04: je     0x180209c64
00209c06: mov    rbx, qword ptr [rdi + 0x90]
00209c0d: xor    edx, edx
00209c0f: call   0x1820f4cb0                              ; ʿʶʴˀʴʾʵʵʶʳʲ$$ʶˀʲʵʳˁʾʾˀʼʻ
00209c14: mov    r8, qword ptr [rdi + 0x120]
00209c1b: test   r8, r8
00209c1e: je     0x180209c64
00209c20: test   rbx, rbx
00209c23: je     0x180209c64
00209c25: movzx  r8d, byte ptr [r8 + 0x42]
00209c2a: xor    r9d, r9d
00209c2d: movaps xmm1, xmm0
00209c30: mov    rcx, rbx
00209c33: call   0x18014d0d0                              ; SPBar$$ʸʿʲˁʴʾˁʴʻʳʼ
00209c38: mov    rcx, qword ptr [rdi + 0x120]
00209c3f: test   rcx, rcx
00209c42: je     0x180209c64
00209c44: mov    rax, qword ptr [rcx]
00209c47: mov    rdx, qword ptr [rax + 0x1e0]
00209c4e: mov    rbx, qword ptr [rsp + 0x30]
00209c53: mov    rsi, qword ptr [rsp + 0x38]
00209c58: add    rsp, 0x20
00209c5c: pop    rdi
00209c5d: jmp    qword ptr [rax + 0x1d8]
00209c64: call   0x182f60c50
00209c69: int3   
00209c6a: int3   
