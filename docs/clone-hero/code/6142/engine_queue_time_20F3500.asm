020f3500: mov    qword ptr [rsp + 8], rbx
020f3505: push   rdi
020f3506: sub    rsp, 0x30
020f350a: cmp    byte ptr [rip + 0x1e25eb2], 0            ; [0x3f193c3] (bss)
020f3511: mov    rdi, rcx
020f3514: movaps xmmword ptr [rsp + 0x20], xmm6
020f3519: movaps xmm6, xmm1
020f351c: jne    0x1820f3549
020f351e: lea    rcx, [rip + 0x1c1aeb3]                   ; [0x3d0e3d8] metamethod:Method$System.Collections.Generic.List<double>.Add()
020f3525: call   0x182f609b0
020f352a: lea    rcx, [rip + 0x1c1b30f]                   ; [0x3d0e840] metamethod:Method$System.Collections.Generic.List<double>.get_Capacity()
020f3531: call   0x182f609b0
020f3536: lea    rcx, [rip + 0x1c1b3bb]                   ; [0x3d0e8f8] metamethod:Method$System.Collections.Generic.List<double>.get_Count()
020f353d: call   0x182f609b0
020f3542: mov    byte ptr [rip + 0x1e25e7a], 1            ; [0x3f193c3] (bss)
020f3549: mov    rbx, qword ptr [rdi + 0x188]
020f3550: test   rbx, rbx
020f3553: je     0x1820f35e7
020f3559: mov    rdx, qword ptr [rip + 0x1c1b2e0]         ; [0x3d0e840] metamethod:Method$System.Collections.Generic.List<double>.get_Capacity()
020f3560: mov    rcx, qword ptr [rdi + 0x188]
020f3567: mov    ebx, dword ptr [rbx + 0x18]
020f356a: call   0x180011900                              ; System.Diagnostics.SynchronizedList<object>$$get_Count
020f356f: cmp    ebx, eax
020f3571: je     0x1820f35b3
020f3573: mov    rcx, qword ptr [rdi + 0x188]
020f357a: test   rcx, rcx
020f357d: je     0x1820f35e7
020f357f: mov    r9, qword ptr [rip + 0x1c1ae52]          ; [0x3d0e3d8] metamethod:Method$System.Collections.Generic.List<double>.Add()
020f3586: inc    dword ptr [rcx + 0x1c]
020f3589: mov    rdx, qword ptr [rcx + 0x10]
020f358d: test   rdx, rdx
020f3590: je     0x1820f35e7
020f3592: movsxd r8, dword ptr [rcx + 0x18]
020f3596: cmp    r8d, dword ptr [rdx + 0x18]
020f359a: jb     0x1820f35c3
020f359c: mov    rax, qword ptr [r9 + 0x20]
020f35a0: movaps xmm1, xmm6
020f35a3: mov    r8, qword ptr [rax + 0xc0]
020f35aa: mov    r8, qword ptr [r8 + 0x70]
020f35ae: call   0x180746ea0                              ; System.Collections.Generic.List<double>$$AddWithResize
020f35b3: mov    rbx, qword ptr [rsp + 0x40]
020f35b8: movaps xmm6, xmmword ptr [rsp + 0x20]
020f35bd: add    rsp, 0x30
020f35c1: pop    rdi
020f35c2: ret    
020f35c3: lea    eax, [r8 + 1]
020f35c7: mov    dword ptr [rcx + 0x18], eax
020f35ca: cmp    r8d, dword ptr [rdx + 0x18]
020f35ce: jae    0x1820f35ed
020f35d0: mov    rbx, qword ptr [rsp + 0x40]
020f35d5: movsd  qword ptr [rdx + r8*8 + 0x20], xmm6
020f35dc: movaps xmm6, xmmword ptr [rsp + 0x20]
020f35e1: add    rsp, 0x30
020f35e5: pop    rdi
020f35e6: ret    
020f35e7: call   0x182f60c50
020f35ec: int3   
020f35ed: call   0x182f60c40
020f35f2: int3   
020f35f3: int3   
