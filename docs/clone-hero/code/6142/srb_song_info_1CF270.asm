001cf270: mov    qword ptr [rsp + 8], rbx
001cf275: mov    qword ptr [rsp + 0x10], rsi
001cf27a: push   rdi
001cf27b: sub    rsp, 0x20
001cf27f: cmp    byte ptr [rip + 0x3d3d7a1], 0            ; [0x3f0ca27] (bss)
001cf286: mov    rbx, r8
001cf289: mov    rdi, rdx
001cf28c: mov    rsi, rcx
001cf28f: jne    0x1801cf2b0
001cf291: lea    rcx, [rip + 0x3ace050]                   ; [0x3c9d2e8] meta:byte[]_TypeInfo
001cf298: call   0x182f609b0
001cf29d: lea    rcx, [rip + 0x3acd41c]                   ; [0x3c9c6c0] meta:ʽʼʲʴʲˀʸʻʸʲʹ_TypeInfo
001cf2a4: call   0x182f609b0
001cf2a9: mov    byte ptr [rip + 0x3d3d777], 1            ; [0x3f0ca27] (bss)
001cf2b0: mov    rcx, qword ptr [rip + 0x3acd409]         ; [0x3c9c6c0] meta:ʽʼʲʴʲˀʸʻʸʲʹ_TypeInfo
001cf2b7: cmp    dword ptr [rcx + 0xe0], 0
001cf2be: jne    0x1801cf2c5
001cf2c0: call   0x182f60cf0
001cf2c5: xor    r8d, r8d
001cf2c8: mov    rdx, rbx
001cf2cb: mov    rcx, rdi
001cf2ce: call   0x1801cf5b0                              ; ʽʼʲʴʲˀʸʻʸʲʹ$$ʽʴʺʲʴʲʼʻˁʵʴ
001cf2d3: lea    rcx, [rsi + 0x10]
001cf2d7: mov    qword ptr [rsi + 0x10], rax
001cf2db: mov    rdx, rax
001cf2de: call   0x182f5fc00
001cf2e3: xor    r8d, r8d
001cf2e6: mov    rdx, rbx
001cf2e9: mov    rcx, rdi
001cf2ec: call   0x1801cf5b0                              ; ʽʼʲʴʲˀʸʻʸʲʹ$$ʽʴʺʲʴʲʼʻˁʵʴ
001cf2f1: lea    rcx, [rsi + 0x18]
001cf2f5: mov    qword ptr [rsi + 0x18], rax
001cf2f9: mov    rdx, rax
001cf2fc: call   0x182f5fc00
001cf301: xor    r8d, r8d
001cf304: mov    rdx, rbx
001cf307: mov    rcx, rdi
001cf30a: call   0x1801cf5b0                              ; ʽʼʲʴʲˀʸʻʸʲʹ$$ʽʴʺʲʴʲʼʻˁʵʴ
001cf30f: lea    rcx, [rsi + 0x20]
001cf313: mov    qword ptr [rsi + 0x20], rax
001cf317: mov    rdx, rax
001cf31a: call   0x182f5fc00
001cf31f: xor    r8d, r8d
001cf322: mov    rdx, rbx
001cf325: mov    rcx, rdi
001cf328: call   0x1801cf5b0                              ; ʽʼʲʴʲˀʸʻʸʲʹ$$ʽʴʺʲʴʲʼʻˁʵʴ
001cf32d: lea    rcx, [rsi + 0x28]
001cf331: mov    qword ptr [rsi + 0x28], rax
001cf335: mov    rdx, rax
001cf338: call   0x182f5fc00
001cf33d: xor    r8d, r8d
001cf340: mov    rdx, rbx
001cf343: mov    rcx, rdi
001cf346: call   0x1801cf5b0                              ; ʽʼʲʴʲˀʸʻʸʲʹ$$ʽʴʺʲʴʲʼʻˁʵʴ
001cf34b: lea    rcx, [rsi + 0x30]
001cf34f: mov    qword ptr [rsi + 0x30], rax
001cf353: mov    rdx, rax
001cf356: call   0x182f5fc00
001cf35b: xor    r8d, r8d
001cf35e: mov    rdx, rbx
001cf361: mov    rcx, rdi
001cf364: call   0x1801cf5b0                              ; ʽʼʲʴʲˀʸʻʸʲʹ$$ʽʴʺʲʴʲʼʻˁʵʴ
001cf369: lea    rcx, [rsi + 0x38]
001cf36d: mov    qword ptr [rsi + 0x38], rax
001cf371: mov    rdx, rax
001cf374: call   0x182f5fc00
001cf379: xor    r8d, r8d
001cf37c: mov    rdx, rbx
001cf37f: mov    rcx, rdi
001cf382: call   0x1801cf5b0                              ; ʽʼʲʴʲˀʸʻʸʲʹ$$ʽʴʺʲʴʲʼʻˁʵʴ
001cf387: lea    rcx, [rsi + 0x40]
001cf38b: mov    qword ptr [rsi + 0x40], rax
001cf38f: mov    rdx, rax
001cf392: call   0x182f5fc00
001cf397: xor    r8d, r8d
001cf39a: mov    rdx, rbx
001cf39d: mov    rcx, rdi
001cf3a0: call   0x1801cf5b0                              ; ʽʼʲʴʲˀʸʻʸʲʹ$$ʽʴʺʲʴʲʼʻˁʵʴ
001cf3a5: lea    rcx, [rsi + 0x48]
001cf3a9: mov    qword ptr [rsi + 0x48], rax
001cf3ad: mov    rdx, rax
001cf3b0: call   0x182f5fc00
001cf3b5: test   rdi, rdi
001cf3b8: je     0x1801cf599
001cf3be: movsxd rax, dword ptr [rbx]
001cf3c1: cmp    eax, dword ptr [rdi + 0x18]
001cf3c4: jae    0x1801cf59f
001cf3ca: movzx  ecx, byte ptr [rax + rdi + 0x20]
001cf3cf: inc    dword ptr [rbx]
001cf3d1: mov    byte ptr [rsi + 0x50], cl
001cf3d4: movsxd rax, dword ptr [rbx]
001cf3d7: cmp    eax, dword ptr [rdi + 0x18]
001cf3da: jae    0x1801cf59f
001cf3e0: movzx  ecx, byte ptr [rax + rdi + 0x20]
001cf3e5: inc    dword ptr [rbx]
001cf3e7: mov    byte ptr [rsi + 0x51], cl
001cf3ea: movsxd rax, dword ptr [rbx]
001cf3ed: cmp    eax, dword ptr [rdi + 0x18]
001cf3f0: jae    0x1801cf59f
001cf3f6: movzx  ecx, byte ptr [rax + rdi + 0x20]
001cf3fb: inc    dword ptr [rbx]
001cf3fd: mov    byte ptr [rsi + 0x52], cl
001cf400: movsxd rax, dword ptr [rbx]
001cf403: cmp    eax, dword ptr [rdi + 0x18]
001cf406: jae    0x1801cf59f
001cf40c: movzx  ecx, byte ptr [rax + rdi + 0x20]
001cf411: inc    dword ptr [rbx]
001cf413: mov    byte ptr [rsi + 0x53], cl
001cf416: movsxd rax, dword ptr [rbx]
001cf419: cmp    eax, dword ptr [rdi + 0x18]
001cf41c: jae    0x1801cf59f
001cf422: movzx  ecx, byte ptr [rax + rdi + 0x20]
001cf427: inc    dword ptr [rbx]
001cf429: mov    byte ptr [rsi + 0x54], cl
001cf42c: movsxd rax, dword ptr [rbx]
001cf42f: cmp    eax, dword ptr [rdi + 0x18]
001cf432: jae    0x1801cf59f
001cf438: movzx  ecx, byte ptr [rax + rdi + 0x20]
001cf43d: inc    dword ptr [rbx]
001cf43f: mov    byte ptr [rsi + 0x55], cl
001cf442: movsxd rax, dword ptr [rbx]
001cf445: cmp    eax, dword ptr [rdi + 0x18]
001cf448: jae    0x1801cf59f
001cf44e: movzx  ecx, byte ptr [rax + rdi + 0x20]
001cf453: inc    dword ptr [rbx]
001cf455: mov    byte ptr [rsi + 0x56], cl
001cf458: movsxd rax, dword ptr [rbx]
001cf45b: cmp    eax, dword ptr [rdi + 0x18]
001cf45e: jae    0x1801cf59f
001cf464: movzx  ecx, byte ptr [rax + rdi + 0x20]
001cf469: inc    dword ptr [rbx]
001cf46b: mov    byte ptr [rsi + 0x57], cl
001cf46e: movsxd rax, dword ptr [rbx]
001cf471: cmp    eax, dword ptr [rdi + 0x18]
001cf474: jae    0x1801cf59f
001cf47a: movzx  ecx, byte ptr [rax + rdi + 0x20]
001cf47f: inc    dword ptr [rbx]
001cf481: mov    byte ptr [rsi + 0x58], cl
001cf484: movsxd rax, dword ptr [rbx]
001cf487: cmp    eax, dword ptr [rdi + 0x18]
001cf48a: jae    0x1801cf59f
001cf490: movzx  ecx, byte ptr [rax + rdi + 0x20]
001cf495: inc    dword ptr [rbx]
001cf497: mov    byte ptr [rsi + 0x59], cl
001cf49a: movsxd rax, dword ptr [rbx]
001cf49d: cmp    eax, dword ptr [rdi + 0x18]
001cf4a0: jae    0x1801cf59f
001cf4a6: movzx  ecx, byte ptr [rax + rdi + 0x20]
001cf4ab: inc    dword ptr [rbx]
001cf4ad: mov    byte ptr [rsi + 0x5a], cl
001cf4b0: movsxd rax, dword ptr [rbx]
001cf4b3: cmp    eax, dword ptr [rdi + 0x18]
001cf4b6: jae    0x1801cf59f
001cf4bc: movzx  ecx, byte ptr [rax + rdi + 0x20]
001cf4c1: inc    dword ptr [rbx]
001cf4c3: mov    byte ptr [rsi + 0x5b], cl
001cf4c6: movsxd rax, dword ptr [rbx]
001cf4c9: cmp    eax, dword ptr [rdi + 0x18]
001cf4cc: jae    0x1801cf59f
001cf4d2: mov    ecx, dword ptr [rax + rdi + 0x20]
001cf4d6: xor    r8d, r8d
001cf4d9: add    dword ptr [rbx], 4
001cf4dc: mov    rdx, rbx
001cf4df: mov    dword ptr [rsi + 0x60], ecx
001cf4e2: mov    rcx, rdi
001cf4e5: call   0x1801cf5b0                              ; ʽʼʲʴʲˀʸʻʸʲʹ$$ʽʴʺʲʴʲʼʻˁʵʴ
001cf4ea: lea    rcx, [rsi + 0x68]
001cf4ee: mov    qword ptr [rsi + 0x68], rax
001cf4f2: mov    rdx, rax
001cf4f5: call   0x182f5fc00
001cf4fa: movsxd rax, dword ptr [rbx]
001cf4fd: cmp    eax, dword ptr [rdi + 0x18]
001cf500: jae    0x1801cf59f
001cf506: mov    ecx, dword ptr [rax + rdi + 0x20]
001cf50a: add    dword ptr [rbx], 4
001cf50d: mov    dword ptr [rsi + 0x70], ecx
001cf510: movsxd rax, dword ptr [rbx]
001cf513: cmp    eax, dword ptr [rdi + 0x18]
001cf516: jae    0x1801cf59f
001cf51c: mov    ecx, dword ptr [rax + rdi + 0x20]
001cf520: add    dword ptr [rbx], 4
001cf523: mov    dword ptr [rsi + 0x74], ecx
001cf526: movsxd rax, dword ptr [rbx]
001cf529: cmp    eax, dword ptr [rdi + 0x18]
001cf52c: jae    0x1801cf59f
001cf52e: mov    ecx, dword ptr [rax + rdi + 0x20]
001cf532: mov    edx, 0x10
001cf537: add    dword ptr [rbx], 4
001cf53a: mov    dword ptr [rsi + 0x78], ecx
001cf53d: mov    rcx, qword ptr [rip + 0x3acdda4]         ; [0x3c9d2e8] meta:byte[]_TypeInfo
001cf544: call   0x182f5fc80
001cf549: lea    rcx, [rsi + 0x80]
001cf550: mov    qword ptr [rsi + 0x80], rax
001cf557: mov    rdx, rax
001cf55a: call   0x182f5fc00
001cf55f: mov    rdx, qword ptr [rsi + 0x80]
001cf566: test   rdx, rdx
001cf569: je     0x1801cf599
001cf56b: movsxd rax, dword ptr [rbx]
001cf56e: cmp    eax, dword ptr [rdi + 0x18]
001cf571: jae    0x1801cf59f
001cf573: cmp    dword ptr [rdx + 0x18], 0
001cf577: jbe    0x1801cf59f
001cf579: mov    ecx, dword ptr [rbx]
001cf57b: movups xmm0, xmmword ptr [rax + rdi + 0x20]
001cf580: mov    rsi, qword ptr [rsp + 0x38]
001cf585: lea    eax, [rcx + 0x10]
001cf588: movups xmmword ptr [rdx + 0x20], xmm0
001cf58c: mov    dword ptr [rbx], eax
001cf58e: mov    rbx, qword ptr [rsp + 0x30]
001cf593: add    rsp, 0x20
001cf597: pop    rdi
001cf598: ret    
001cf599: call   0x182f60c50
001cf59e: int3   
001cf59f: call   0x182f60c40
001cf5a4: int3   
001cf5a5: int3   
