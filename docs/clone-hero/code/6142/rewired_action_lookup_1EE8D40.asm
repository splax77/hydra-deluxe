01ee8d40: push   rbx
01ee8d42: sub    rsp, 0x20
01ee8d46: mov    r11, qword ptr [rcx + 0xd8]
01ee8d4d: movsxd r10, r8d
01ee8d50: movsxd rbx, edx
01ee8d53: test   r11, r11
01ee8d56: je     0x181ee8e0c
01ee8d5c: test   r8d, r8d
01ee8d5f: js     0x181ee8de9
01ee8d65: cmp    r10d, dword ptr [r11 + 0x34]
01ee8d69: jg     0x181ee8de9
01ee8d6b: mov    r8, qword ptr [r11 + 0x20]
01ee8d6f: test   r8, r8
01ee8d72: je     0x181ee8e0c
01ee8d78: cmp    r10d, dword ptr [r8 + 0x18]
01ee8d7c: jae    0x181ee8e12
01ee8d82: mov    rdx, qword ptr [r8 + r10*8 + 0x20]
01ee8d87: test   rdx, rdx
01ee8d8a: je     0x181ee8de4
01ee8d8c: movsxd rdx, dword ptr [rdx + 0x1c]
01ee8d90: test   edx, edx
01ee8d92: js     0x181ee8e04
01ee8d94: cmp    ebx, 0x98967f
01ee8d9a: je     0x181ee8dcb
01ee8d9c: mov    r8, qword ptr [rcx + 0x60]
01ee8da0: test   r8, r8
01ee8da3: je     0x181ee8e0c
01ee8da5: mov    rcx, qword ptr [r8 + 0x10]
01ee8da9: cmp    ebx, dword ptr [rcx]
01ee8dab: jae    0x181ee8e12
01ee8dad: mov    r9, qword ptr [rcx + 0x10]
01ee8db1: cmp    edx, r9d
01ee8db4: jae    0x181ee8e12
01ee8db6: mov    rax, rbx
01ee8db9: imul   rax, r9
01ee8dbd: add    rax, rdx
01ee8dc0: mov    rax, qword ptr [r8 + rax*8 + 0x20]
01ee8dc5: add    rsp, 0x20
01ee8dc9: pop    rbx
01ee8dca: ret    
01ee8dcb: mov    rcx, qword ptr [rcx + 0x58]
01ee8dcf: test   rcx, rcx
01ee8dd2: je     0x181ee8e0c
01ee8dd4: cmp    edx, dword ptr [rcx + 0x18]
01ee8dd7: jae    0x181ee8e12
01ee8dd9: mov    rax, qword ptr [rcx + rdx*8 + 0x20]
01ee8dde: add    rsp, 0x20
01ee8de2: pop    rbx
01ee8de3: ret    
01ee8de4: test   r9b, r9b
01ee8de7: jmp    0x181ee8df4
01ee8de9: mov    ecx, r10d
01ee8dec: not    ecx
01ee8dee: shr    ecx, 0x1f
01ee8df1: test   r9b, cl
01ee8df4: je     0x181ee8e04
01ee8df6: xor    r8d, r8d
01ee8df9: mov    edx, r10d
01ee8dfc: mov    rcx, r11
01ee8dff: call   0x181ee42d0                              ; aPZHvGUafaufzJumPeIpUkMzvfNC$$mhmgemUxsUoNgyVuwvxnbHFMzJPg
01ee8e04: xor    eax, eax
01ee8e06: add    rsp, 0x20
01ee8e0a: pop    rbx
01ee8e0b: ret    
01ee8e0c: call   0x182f60c50
01ee8e11: int3   
01ee8e12: call   0x182f60c40
01ee8e17: int3   
01ee8e18: int3   
