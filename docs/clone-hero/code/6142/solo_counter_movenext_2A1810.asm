002a1810: mov    qword ptr [rsp + 0x20], rbx
002a1815: push   rdi
002a1816: sub    rsp, 0x30
002a181a: cmp    byte ptr [rip + 0x3c6bff3], 0            ; [0x3f0d814] (bss)
002a1821: mov    rdi, rcx
002a1824: jne    0x1802a1869
002a1826: lea    rcx, [rip + 0x3a6cf0b]                   ; [0x3d0e738] meta:int_TypeInfo
002a182d: call   0x182f609b0
002a1832: lea    rcx, [rip + 0x3a306ff]                   ; [0x3cd1f38] meta:SoloCounter_TypeInfo
002a1839: call   0x182f609b0
002a183e: lea    rcx, [rip + 0x3a63dcb]                   ; [0x3d05610] str:'{0}'
002a1845: call   0x182f609b0
002a184a: lea    rcx, [rip + 0x3a30947]                   ; [0x3cd2198] str:'%points%'
002a1851: call   0x182f609b0
002a1856: lea    rcx, [rip + 0x3a12613]                   ; [0x3cb3e70] str:''
002a185d: call   0x182f609b0
002a1862: mov    byte ptr [rip + 0x3c6bfab], 1            ; [0x3f0d814] (bss)
002a1869: mov    ecx, dword ptr [rdi + 0x10]
002a186c: mov    rbx, qword ptr [rdi + 0x20]
002a1870: test   ecx, ecx
002a1872: je     0x1802a1a22
002a1878: sub    ecx, 1
002a187b: je     0x1802a1a22
002a1881: sub    ecx, 1
002a1884: je     0x1802a19cc
002a188a: sub    ecx, 1
002a188d: je     0x1802a18ec
002a188f: cmp    ecx, 1
002a1892: jne    0x1802a18df
002a1894: mov    dword ptr [rdi + 0x10], 0xffffffff
002a189b: test   rbx, rbx
002a189e: je     0x1802a1b1b
002a18a4: mov    rcx, qword ptr [rbx + 0x38]
002a18a8: test   rcx, rcx
002a18ab: je     0x1802a1b1b
002a18b1: xor    r8d, r8d
002a18b4: xor    edx, edx
002a18b6: call   0x182877d00                              ; UnityEngine.Behaviour$$set_enabled
002a18bb: mov    rcx, qword ptr [rbx + 0x28]
002a18bf: test   rcx, rcx
002a18c2: je     0x1802a1b1b
002a18c8: mov    rax, qword ptr [rcx]
002a18cb: mov    rdx, qword ptr [rip + 0x3a1259e]         ; [0x3cb3e70] str:''
002a18d2: mov    r8, qword ptr [rax + 0x5f0]
002a18d9: call   qword ptr [rax + 0x5e8]
002a18df: xor    al, al
002a18e1: mov    rbx, qword ptr [rsp + 0x58]
002a18e6: add    rsp, 0x30
002a18ea: pop    rdi
002a18eb: ret    
002a18ec: mov    qword ptr [rsp + 0x48], rbp
002a18f1: mov    qword ptr [rsp + 0x50], rsi
002a18f6: mov    dword ptr [rdi + 0x10], 0xffffffff
002a18fd: test   rbx, rbx
002a1900: je     0x1802a1b27
002a1906: mov    rax, qword ptr [rip + 0x3a3062b]         ; [0x3cd1f38] meta:SoloCounter_TypeInfo
002a190d: mov    rcx, qword ptr [rax + 0xb8]
002a1914: mov    rax, qword ptr [rcx]
002a1917: test   rax, rax
002a191a: je     0x1802a1b27
002a1920: cmp    dword ptr [rax + 0x18], 8
002a1924: jbe    0x1802a1b21
002a192a: mov    rbp, qword ptr [rax + 0x60]
002a192e: lea    rdx, [rsp + 0x40]
002a1933: mov    eax, dword ptr [rbx + 0x80]
002a1939: mov    rcx, qword ptr [rip + 0x3a6cdf8]         ; [0x3d0e738] meta:int_TypeInfo
002a1940: mov    rsi, qword ptr [rbx + 0x28]
002a1944: mov    dword ptr [rsp + 0x40], eax
002a1948: call   0x182f5fbe0
002a194d: mov    rcx, qword ptr [rip + 0x3a63cbc]         ; [0x3d05610] str:'{0}'
002a1954: xor    r8d, r8d
002a1957: mov    rdx, rax
002a195a: call   0x181982590                              ; System.String$$Format
002a195f: test   rbp, rbp
002a1962: je     0x1802a1b27
002a1968: mov    rdx, qword ptr [rip + 0x3a30829]         ; [0x3cd2198] str:'%points%'
002a196f: xor    r9d, r9d
002a1972: mov    r8, rax
002a1975: mov    rcx, rbp
002a1978: call   0x181986d10                              ; System.String$$Replace
002a197d: test   rsi, rsi
002a1980: je     0x1802a1b27
002a1986: mov    r9, qword ptr [rsi]
002a1989: mov    rdx, rax
002a198c: mov    rcx, rsi
002a198f: mov    r8, qword ptr [r9 + 0x5f0]
002a1996: call   qword ptr [r9 + 0x5e8]
002a199d: mov    rdx, qword ptr [rbx + 0x70]
002a19a1: lea    rcx, [rdi + 0x18]
002a19a5: mov    qword ptr [rdi + 0x18], rdx
002a19a9: call   0x182f5fc00
002a19ae: mov    rbp, qword ptr [rsp + 0x48]
002a19b3: mov    al, 1
002a19b5: mov    rsi, qword ptr [rsp + 0x50]
002a19ba: mov    dword ptr [rdi + 0x10], 4
002a19c1: mov    rbx, qword ptr [rsp + 0x58]
002a19c6: add    rsp, 0x30
002a19ca: pop    rdi
002a19cb: ret    
002a19cc: mov    dword ptr [rdi + 0x10], 0xffffffff
002a19d3: test   rbx, rbx
002a19d6: je     0x1802a1b1b
002a19dc: mov    rcx, qword ptr [rbx + 0x28]
002a19e0: test   rcx, rcx
002a19e3: je     0x1802a1b1b
002a19e9: mov    rax, qword ptr [rcx]
002a19ec: mov    rdx, qword ptr [rbx + 0x78]
002a19f0: mov    r8, qword ptr [rax + 0x5f0]
002a19f7: call   qword ptr [rax + 0x5e8]
002a19fd: mov    rdx, qword ptr [rbx + 0x70]
002a1a01: lea    rcx, [rdi + 0x18]
002a1a05: mov    qword ptr [rdi + 0x18], rdx
002a1a09: call   0x182f5fc00
002a1a0e: mov    al, 1
002a1a10: mov    dword ptr [rdi + 0x10], 3
002a1a17: mov    rbx, qword ptr [rsp + 0x58]
002a1a1c: add    rsp, 0x30
002a1a20: pop    rdi
002a1a21: ret    
002a1a22: mov    dword ptr [rdi + 0x10], 0xffffffff
002a1a29: test   rbx, rbx
002a1a2c: je     0x1802a1b1b
002a1a32: cmp    byte ptr [rbx + 0x50], 0
002a1a36: je     0x1802a1a78
002a1a38: mov    rax, qword ptr [rbx + 0x20]
002a1a3c: test   rax, rax
002a1a3f: je     0x1802a1b1b
002a1a45: movsd  xmm0, qword ptr [rax + 0x70]
002a1a4a: comisd xmm0, xmmword ptr [rbx + 0x48]
002a1a4f: jb     0x1802a1a78
002a1a51: lea    rcx, [rdi + 0x18]
002a1a55: mov    qword ptr [rdi + 0x18], 0
002a1a5d: xor    edx, edx
002a1a5f: call   0x182f5fc00
002a1a64: mov    al, 1
002a1a66: mov    dword ptr [rdi + 0x10], 2
002a1a6d: mov    rbx, qword ptr [rsp + 0x58]
002a1a72: add    rsp, 0x30
002a1a76: pop    rdi
002a1a77: ret    
002a1a78: cmp    byte ptr [rbx + 0x51], 0
002a1a7c: je     0x1802a1af6
002a1a7e: movss  xmm0, dword ptr [rbx + 0x54]
002a1a83: subss  xmm0, dword ptr [rip + 0x2dc3ee1]        ; [0x306596c] flt=0.029999999329447746 i=1022739087
002a1a8b: movss  xmm1, dword ptr [rip + 0x2dc2329]        ; [0x3063dbc] flt=1.0 i=1065353216
002a1a93: movss  dword ptr [rbx + 0x54], xmm0
002a1a98: movss  xmm0, dword ptr [rbx + 0x58]
002a1a9d: subss  xmm0, dword ptr [rip + 0x2dc3ec7]        ; [0x306596c] flt=0.029999999329447746 i=1022739087
002a1aa5: movss  dword ptr [rbx + 0x58], xmm0
002a1aaa: comiss xmm1, dword ptr [rbx + 0x54]
002a1aae: jbe    0x1802a1ac2
002a1ab0: mov    dword ptr [rbx + 0x58], 0x3f800000
002a1ab7: mov    dword ptr [rbx + 0x54], 0x3f800000
002a1abe: mov    byte ptr [rbx + 0x51], 0
002a1ac2: mov    rcx, qword ptr [rbx + 0x30]
002a1ac6: test   rcx, rcx
002a1ac9: je     0x1802a1b1b
002a1acb: movss  xmm0, dword ptr [rbx + 0x54]
002a1ad0: lea    rdx, [rsp + 0x20]
002a1ad5: movss  xmm1, dword ptr [rbx + 0x58]
002a1ada: xor    r8d, r8d
002a1add: movss  dword ptr [rsp + 0x20], xmm0
002a1ae3: movss  dword ptr [rsp + 0x24], xmm1
002a1ae9: mov    dword ptr [rsp + 0x28], 0
002a1af1: call   0x18288a650                              ; UnityEngine.Transform$$set_localScale
002a1af6: mov    rdx, qword ptr [rbx + 0x68]
002a1afa: lea    rcx, [rdi + 0x18]
002a1afe: mov    qword ptr [rdi + 0x18], rdx
002a1b02: call   0x182f5fc00
002a1b07: mov    rbx, qword ptr [rsp + 0x58]
002a1b0c: mov    al, 1
002a1b0e: mov    dword ptr [rdi + 0x10], 1
002a1b15: add    rsp, 0x30
002a1b19: pop    rdi
002a1b1a: ret    
002a1b1b: call   0x182f60c50
002a1b20: int3   
002a1b21: call   0x182f60c40
002a1b26: int3   
002a1b27: call   0x182f60c50
002a1b2c: int3   
002a1b2d: int3   
