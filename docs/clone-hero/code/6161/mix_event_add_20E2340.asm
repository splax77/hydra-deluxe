020e2340: push   rbx
020e2342: push   rbp
020e2343: push   rsi
020e2344: push   rdi
020e2345: sub    rsp, 0x38
020e2349: cmp    byte ptr [rip + 0x1e4eacd], 0            ; [0x3f30e1d] (bss)
020e2350: mov    rdi, r9
020e2353: mov    rsi, r8
020e2356: movzx  ebp, dl
020e2359: mov    rbx, rcx
020e235c: jne    0x1820e237d
020e235e: lea    rcx, [rip + 0x1c04963]                   ; [0x3ce6cc8] metamethod:Method$System.Collections.Generic.List<ʲˀʿʹʹʻʵʺʴʻʷ>.Add()
020e2365: call   0x182f719d0
020e236a: lea    rcx, [rip + 0x1c2f34f]                   ; [0x3d116c0] metamethod:Method$ˁʽˀʻʿʿʳʸʵʴʵ.ʺʳʵˀʺʻʳʳʲʼʸ<ʲˀʿʹʹʻʵʺʴʻʷ>.ʺʹʽʳʵʼʺʾʾʷʿ()
020e2371: call   0x182f719d0
020e2376: mov    byte ptr [rip + 0x1e4eaa0], 1            ; [0x3f30e1d] (bss)
020e237d: mov    rcx, qword ptr [rbx + 0x28]
020e2381: test   rcx, rcx
020e2384: je     0x1820e242f
020e238a: mov    rdx, qword ptr [rip + 0x1c2f32f]         ; [0x3d116c0] metamethod:Method$ˁʽˀʻʿʿʳʸʵʴʵ.ʺʳʵˀʺʻʳʳʲʼʸ<ʲˀʿʹʹʻʵʺʴʻʷ>.ʺʹʽʳʵʼʺʾʾʷʿ()
020e2391: mov    rbx, qword ptr [rbx + 0x90]
020e2398: call   0x180ff4e40                              ; ˁʽˀʻʿʿʳʸʵʴʵ.ʺʳʵˀʺʻʳʳʲʼʸ<object>$$ʺʹʽʳʵʼʺʾʾʷʿ
020e239d: test   rax, rax
020e23a0: je     0x1820e242f
020e23a6: mov    r9, rdi
020e23a9: mov    qword ptr [rsp + 0x20], 0
020e23b2: mov    r8, rsi
020e23b5: movzx  edx, bpl
020e23b9: mov    rcx, rax
020e23bc: call   0x1821671d0                              ; ʲˀʿʹʹʻʵʺʴʻʷ$$ʺʹʻʷʹʸʵˁʻʴʺ
020e23c1: mov    r9, rax
020e23c4: test   rbx, rbx
020e23c7: je     0x1820e242f
020e23c9: mov    rax, qword ptr [rip + 0x1c048f8]         ; [0x3ce6cc8] metamethod:Method$System.Collections.Generic.List<ʲˀʿʹʹʻʵʺʴʻʷ>.Add()
020e23d0: inc    dword ptr [rbx + 0x1c]
020e23d3: mov    rcx, qword ptr [rbx + 0x10]
020e23d7: test   rcx, rcx
020e23da: je     0x1820e242f
020e23dc: movsxd rdx, dword ptr [rbx + 0x18]
020e23e0: cmp    edx, dword ptr [rcx + 0x18]
020e23e3: jb     0x1820e2407
020e23e5: mov    rax, qword ptr [rax + 0x20]
020e23e9: mov    rdx, r9
020e23ec: mov    rcx, rbx
020e23ef: mov    r8, qword ptr [rax + 0xc0]
020e23f6: mov    r8, qword ptr [r8 + 0x70]
020e23fa: add    rsp, 0x38
020e23fe: pop    rdi
020e23ff: pop    rsi
020e2400: pop    rbp
020e2401: pop    rbx
020e2402: jmp    0x180785510                              ; System.Collections.Generic.List<object>$$AddWithResize
020e2407: lea    eax, [rdx + 1]
020e240a: mov    dword ptr [rbx + 0x18], eax
020e240d: cmp    edx, dword ptr [rcx + 0x18]
020e2410: jae    0x1820e2435
020e2412: mov    qword ptr [rcx + rdx*8 + 0x20], r9
020e2417: lea    rcx, [rcx + rdx*8]
020e241b: add    rcx, 0x20
020e241f: mov    rdx, r9
020e2422: add    rsp, 0x38
020e2426: pop    rdi
020e2427: pop    rsi
020e2428: pop    rbp
020e2429: pop    rbx
020e242a: jmp    0x182f70bf0
020e242f: call   0x182f71c70
020e2434: int3   
020e2435: call   0x182f71c60
020e243a: int3   
020e243b: int3   
