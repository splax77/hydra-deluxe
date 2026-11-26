020de680: push   rbx
020de682: cmp    byte ptr [rcx + 0xf0], 0
020de689: jne    0x1820de76c
020de68f: movzx  eax, word ptr [rcx + 0x2c4]
020de696: and    ax, dx
020de699: cmp    ax, dx
020de69c: je     0x1820de735
020de6a2: cmp    word ptr [rcx + 0x2c4], 0
020de6aa: je     0x1820de6d4
020de6ac: cmp    byte ptr [rcx + 0x2c8], 0
020de6b3: je     0x1820de6d4
020de6b5: cmp    byte ptr [rcx + 0x2f0], 0
020de6bc: jne    0x1820de6d4
020de6be: test   dl, 1
020de6c1: je     0x1820de6d4
020de6c3: xor    eax, eax
020de6c5: mov    byte ptr [rcx + 0x2f0], 1
020de6cc: mov    dword ptr [rcx + 0x2e8], eax
020de6d2: pop    rbx
020de6d3: ret    
020de6d4: cmp    byte ptr [rcx + 0x308], 0
020de6db: je     0x1820de703
020de6dd: test   byte ptr [rcx + 0x152], 1
020de6e4: je     0x1820de703
020de6e6: movzx  eax, word ptr [rcx + 0x152]
020de6ed: test   eax, 0xfffffff8
020de6f2: je     0x1820de703
020de6f4: test   dx, dx
020de6f7: je     0x1820de703
020de6f9: movzx  eax, dx
020de6fc: test   eax, 0xffffff5c
020de701: jne    0x1820de76c
020de703: xor    eax, eax
020de705: mov    r8b, 1
020de708: mov    dword ptr [rcx + 0x2ec], eax
020de70e: xor    edx, edx
020de710: mov    dword ptr [rcx + 0x2c4], eax
020de716: mov    byte ptr [rcx + 0x2c8], al
020de71c: mov    word ptr [rcx + 0x2f0], ax
020de723: mov    rax, qword ptr [rcx]
020de726: mov    r9, qword ptr [rax + 0x280]
020de72d: pop    rbx
020de72e: jmp    qword ptr [rax + 0x278]
020de735: mov    rax, qword ptr [rcx + 0x100]
020de73c: not    dx
020de73f: and    word ptr [rcx + 0x2c6], dx
020de746: mov    qword ptr [rcx + 0x2d0], rax
020de74d: jne    0x1820de764
020de74f: mov    qword ptr [rcx + 0x2e0], rax
020de756: movzx  eax, word ptr [rcx + 0x2c4]
020de75d: mov    word ptr [rcx + 0x2c6], ax
020de764: xor    eax, eax
020de766: mov    dword ptr [rcx + 0x2e8], eax
020de76c: pop    rbx
020de76d: ret    
020de76e: int3   
