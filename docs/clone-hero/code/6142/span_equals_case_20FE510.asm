020fe510: push   rbx
020fe512: push   rsi
020fe513: push   r15
020fe515: sub    rsp, 0x30
020fe519: cmp    byte ptr [rip + 0x1e1aeb1], 0            ; [0x3f193d1] (bss)
020fe520: movzx  ebx, r8b
020fe524: mov    rsi, rdx
020fe527: mov    r15, rcx
020fe52a: jne    0x1820fe54b
020fe52c: lea    rcx, [rip + 0x1bc80a5]                   ; [0x3cc65d8] meta:char_TypeInfo
020fe533: call   0x182f609b0
020fe538: lea    rcx, [rip + 0x1ba3821]                   ; [0x3ca1d60] metamethod:Method$System.ReadOnlySpan<char>.get_Length()
020fe53f: call   0x182f609b0
020fe544: mov    byte ptr [rip + 0x1e1ae86], 1            ; [0x3f193d1] (bss)
020fe54b: mov    eax, dword ptr [rsi + 8]
020fe54e: mov    qword ptr [rsp + 0x50], rbp
020fe553: mov    qword ptr [rsp + 0x58], rdi
020fe558: mov    qword ptr [rsp + 0x60], r12
020fe55d: mov    qword ptr [rsp + 0x28], r13
020fe562: mov    qword ptr [rsp + 0x20], r14
020fe567: cmp    dword ptr [r15 + 8], eax
020fe56b: jne    0x1820fe662
020fe571: mov    ebp, dword ptr [r15 + 8]
020fe575: test   bl, bl
020fe577: jne    0x1820fe5b2
020fe579: test   ebp, ebp
020fe57b: jle    0x1820fe5ab
020fe57d: xor    ebx, ebx
020fe57f: nop    
020fe580: cmp    ebx, ebp
020fe582: jae    0x1820fe686
020fe588: cmp    ebx, dword ptr [rsi + 8]
020fe58b: jae    0x1820fe686
020fe591: mov    rax, qword ptr [rsi]
020fe594: mov    rcx, qword ptr [r15]
020fe597: movzx  eax, word ptr [rax + rbx*2]
020fe59b: cmp    word ptr [rcx + rbx*2], ax
020fe59f: jne    0x1820fe662
020fe5a5: inc    ebx
020fe5a7: cmp    ebx, ebp
020fe5a9: jl     0x1820fe582
020fe5ab: mov    al, 1
020fe5ad: jmp    0x1820fe664
020fe5b2: test   ebp, ebp
020fe5b4: jle    0x1820fe5ab
020fe5b6: xor    ebx, ebx
020fe5b8: mov    r13d, 0x80
020fe5be: nop    
020fe5c0: cmp    ebx, ebp
020fe5c2: jae    0x1820fe686
020fe5c8: cmp    ebx, dword ptr [rsi + 8]
020fe5cb: jae    0x1820fe686
020fe5d1: mov    rax, qword ptr [r15]
020fe5d4: movzx  edi, word ptr [rax + rbx*2]
020fe5d8: mov    rax, qword ptr [rsi]
020fe5db: cmp    di, r13w
020fe5df: setb   cl
020fe5e2: movzx  r14d, word ptr [rax + rbx*2]
020fe5e7: cmp    r14w, r13w
020fe5eb: setb   al
020fe5ee: cmp    cl, al
020fe5f0: jne    0x1820fe662
020fe5f2: test   al, cl
020fe5f4: jne    0x1820fe628
020fe5f6: mov    rcx, qword ptr [rip + 0x1bc7fdb]         ; [0x3cc65d8] meta:char_TypeInfo
020fe5fd: cmp    dword ptr [rcx + 0xe0], 0
020fe604: jne    0x1820fe60b
020fe606: call   0x182f60cf0
020fe60b: xor    edx, edx
020fe60d: movzx  ecx, di
020fe610: call   0x181a91ab0                              ; System.Char$$ToLowerInvariant
020fe615: xor    edx, edx
020fe617: movzx  ecx, r14w
020fe61b: movzx  edi, ax
020fe61e: call   0x181a91ab0                              ; System.Char$$ToLowerInvariant
020fe623: cmp    di, ax
020fe626: jmp    0x1820fe652
020fe628: lea    eax, [r14 - 0x41]
020fe62c: movzx  edx, r14w
020fe630: or     dx, 0x20
020fe634: movzx  ecx, di
020fe637: cmp    ax, 0x19
020fe63b: lea    eax, [rdi - 0x41]
020fe63e: cmova  dx, r14w
020fe643: or     cx, 0x20
020fe647: cmp    ax, 0x19
020fe64b: cmova  cx, di
020fe64f: cmp    cx, dx
020fe652: jne    0x1820fe662
020fe654: inc    ebx
020fe656: cmp    ebx, ebp
020fe658: jl     0x1820fe5c2
020fe65e: mov    al, 1
020fe660: jmp    0x1820fe664
020fe662: xor    al, al
020fe664: mov    r14, qword ptr [rsp + 0x20]
020fe669: mov    r13, qword ptr [rsp + 0x28]
020fe66e: mov    r12, qword ptr [rsp + 0x60]
020fe673: mov    rdi, qword ptr [rsp + 0x58]
020fe678: mov    rbp, qword ptr [rsp + 0x50]
020fe67d: add    rsp, 0x30
020fe681: pop    r15
020fe683: pop    rsi
020fe684: pop    rbx
020fe685: ret    
020fe686: call   0x182f60c40
020fe68b: int3   
020fe68c: int3   
