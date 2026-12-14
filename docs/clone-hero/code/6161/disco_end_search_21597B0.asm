; 0x21597b0-0x2159900
021597b0: push   rdi
021597b2: push   r14
021597b4: push   r15
021597b6: sub    rsp, 0x20
021597ba: cmp    byte ptr [rip + 0x1dd77b5], 0
021597c1: movzx  r14d, r8b
021597c5: mov    r15d, edx
021597c8: mov    rdi, rcx
021597cb: jne    0x21597ec
021597cd: lea    rcx, [rip + 0x1b8d674]
021597d4: call   0x2f719d0
021597d9: lea    rcx, [rip + 0x1b8d728]
021597e0: call   0x2f719d0
021597e5: mov    byte ptr [rip + 0x1dd778a], 1
021597ec: mov    rcx, qword ptr [rdi + 0x90]
021597f3: mov    qword ptr [rsp + 0x40], rbx
021597f8: mov    qword ptr [rsp + 0x48], rbp
021597fd: mov    qword ptr [rsp + 0x50], rsi
02159802: test   rcx, rcx
02159805: je     0x21598fa
0215980b: mov    r8, qword ptr [rip + 0x1b8d6f6]
02159812: mov    edx, r15d
02159815: call   0x739900
0215981a: mov    rbp, rax
0215981d: mov    ebx, r15d
02159820: mov    esi, r15d
02159823: test   r15d, r15d
02159826: js     0x215987a
02159828: nop    dword ptr [rax + rax]
02159830: mov    rcx, qword ptr [rdi + 0x90]
02159837: test   rcx, rcx
0215983a: je     0x21598fa
02159840: mov    r8, qword ptr [rip + 0x1b8d6c1]
02159847: mov    edx, esi
02159849: call   0x739900
0215984e: test   rax, rax
02159851: je     0x21598fa
02159857: test   rbp, rbp
0215985a: je     0x21598fa
02159860: mov    rcx, qword ptr [rbp + 0x10]
02159864: cmp    qword ptr [rax + 0x10], rcx
02159868: jne    0x215987a
0215986a: cmp    byte ptr [rax + 0x18], r14b
0215986e: mov    ecx, esi
02159870: cmovne ecx, ebx
02159873: sub    esi, 1
02159876: mov    ebx, ecx
02159878: jns    0x2159830
0215987a: mov    rax, qword ptr [rdi + 0x90]
02159881: mov    ecx, ebx
02159883: test   rax, rax
02159886: je     0x21598fa
02159888: cmp    ecx, dword ptr [rax + 0x18]
0215988b: jge    0x21598f3
0215988d: mov    rcx, qword ptr [rdi + 0x90]
02159894: test   rcx, rcx
02159897: je     0x21598fa
02159899: mov    r8, qword ptr [rip + 0x1b8d668]
021598a0: mov    edx, ebx
021598a2: call   0x739900
021598a7: cmp    ebx, r15d
021598aa: je     0x21598c6
021598ac: test   rax, rax
021598af: je     0x21598fa
021598b1: cmp    byte ptr [rax + 0x18], r14b
021598b5: jne    0x21598c6
021598b7: mov    rcx, qword ptr [rax + 0x20]
021598bb: test   rcx, rcx
021598be: je     0x21598fa
021598c0: cmp    dword ptr [rcx + 0x10], 6
021598c4: je     0x21598d8
021598c6: mov    rax, qword ptr [rdi + 0x90]
021598cd: inc    ebx
021598cf: mov    ecx, ebx
021598d1: test   rax, rax
021598d4: je     0x21598fa
021598d6: jmp    0x2159888
021598d8: mov    eax, ebx
021598da: mov    rsi, qword ptr [rsp + 0x50]
021598df: mov    rbp, qword ptr [rsp + 0x48]
021598e4: mov    rbx, qword ptr [rsp + 0x40]
021598e9: add    rsp, 0x20
021598ed: pop    r15
021598ef: pop    r14
021598f1: pop    rdi
021598f2: ret    
021598f3: mov    eax, 0xffffffff
021598f8: jmp    0x21598da
021598fa: call   0x2f71c70
021598ff: int3   
