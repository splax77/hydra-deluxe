01ed2970: push   rbx
01ed2972: sub    rsp, 0x20
01ed2976: cmp    byte ptr [rip + 0x204417a], 0            ; [0x3f16af7] (bss)
01ed297d: mov    rbx, rcx
01ed2980: jne    0x181ed2995
01ed2982: lea    rcx, [rip + 0x1e2108f]                   ; [0x3cf3a18] meta:VoheiydCIUDtmaKfEQYRZBpvhuPMb_TypeInfo
01ed2989: call   0x182f609b0
01ed298e: mov    byte ptr [rip + 0x2044162], 1            ; [0x3f16af7] (bss)
01ed2995: mov    rax, qword ptr [rip + 0x1e2107c]         ; [0x3cf3a18] meta:VoheiydCIUDtmaKfEQYRZBpvhuPMb_TypeInfo
01ed299c: cmp    dword ptr [rax + 0xe0], 0
01ed29a3: jne    0x181ed29b4
01ed29a5: mov    rcx, rax
01ed29a8: call   0x182f60cf0
01ed29ad: mov    rax, qword ptr [rip + 0x1e21064]         ; [0x3cf3a18] meta:VoheiydCIUDtmaKfEQYRZBpvhuPMb_TypeInfo
01ed29b4: mov    rax, qword ptr [rax + 0xb8]
01ed29bb: mov    rcx, qword ptr [rax]
01ed29be: test   rcx, rcx
01ed29c1: je     0x181ed2a2c
01ed29c3: mov    rax, qword ptr [rbx + 0x30]
01ed29c7: test   rax, rax
01ed29ca: je     0x181ed2a2c
01ed29cc: cmp    byte ptr [rcx + 0xfc], 0
01ed29d3: mov    rcx, qword ptr [rax + 0x28]
01ed29d7: je     0x181ed2a1a
01ed29d9: test   rcx, rcx
01ed29dc: je     0x181ed2a2c
01ed29de: test   byte ptr [rcx + 0x30], 2
01ed29e2: jne    0x181ed29ea
01ed29e4: test   byte ptr [rcx + 0x38], 2
01ed29e8: je     0x181ed2a0a
01ed29ea: mov    rcx, qword ptr [rax + 0x28]
01ed29ee: test   byte ptr [rcx + 0x30], 1
01ed29f2: je     0x181ed29fa
01ed29f4: test   byte ptr [rcx + 0x30], 2
01ed29f8: je     0x181ed2a0a
01ed29fa: mov    rcx, qword ptr [rax + 0x28]
01ed29fe: test   byte ptr [rcx + 0x38], 1
01ed2a02: je     0x181ed2a12
01ed2a04: test   byte ptr [rcx + 0x38], 2
01ed2a08: jne    0x181ed2a12
01ed2a0a: xor    al, al
01ed2a0c: add    rsp, 0x20
01ed2a10: pop    rbx
01ed2a11: ret    
01ed2a12: mov    al, 1
01ed2a14: add    rsp, 0x20
01ed2a18: pop    rbx
01ed2a19: ret    
01ed2a1a: test   rcx, rcx
01ed2a1d: je     0x181ed2a2c
01ed2a1f: test   byte ptr [rcx + 0x30], 2
01ed2a23: seta   al
01ed2a26: add    rsp, 0x20
01ed2a2a: pop    rbx
01ed2a2b: ret    
01ed2a2c: call   0x182f60c50
01ed2a31: int3   
01ed2a32: int3   
