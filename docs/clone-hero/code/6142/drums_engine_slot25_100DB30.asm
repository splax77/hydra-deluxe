0100db30: push   rbp
0100db32: push   rsi
0100db33: push   rdi
0100db34: push   r14
0100db36: push   r15
0100db38: sub    rsp, 0x30
0100db3c: lea    rbp, [rsp + 0x30]
0100db41: mov    rax, qword ptr [rdx + 0x20]
0100db45: mov    r15, rcx
0100db48: mov    qword ptr [rbp + 0x30], rbx
0100db4c: mov    rbx, rdx
0100db4f: mov    r8, qword ptr [rax + 0xc0]
0100db56: mov    rax, qword ptr [r8 + 0x38]
0100db5a: mov    edi, dword ptr [rax + 0xfc]
0100db60: mov    rax, qword ptr [rdx + 0x20]
0100db64: mov    r8, qword ptr [rax + 0xc0]
0100db6b: mov    rax, qword ptr [r8 + 0x38]
0100db6f: test   byte ptr [rax + 0x135], 1
0100db76: jne    0x18100db80
0100db78: mov    rcx, rax
0100db7b: call   0x182f65750
0100db80: mov    eax, dword ptr [rax + 0xfc]
0100db86: movabs rdx, 0xffffffffffffff0
0100db90: add    eax, 0x10
0100db93: mov    ecx, eax
0100db95: add    rax, 0xf
0100db99: cmp    rax, rcx
0100db9c: ja     0x18100dba1
0100db9e: mov    rax, rdx
0100dba1: and    rax, 0xfffffffffffffff0
0100dba5: call   0x18302b960
0100dbaa: sub    rsp, rax
0100dbad: lea    rax, [rdi + 0xf]
0100dbb1: lea    rsi, [rsp + 0x30]
0100dbb6: cmp    rax, rdi
0100dbb9: ja     0x18100dbbe
0100dbbb: mov    rax, rdx
0100dbbe: and    rax, 0xfffffffffffffff0
0100dbc2: call   0x18302b960
0100dbc7: sub    rsp, rax
0100dbca: mov    rax, qword ptr [rbx + 0x20]
0100dbce: mov    rcx, qword ptr [rax + 0xc0]
0100dbd5: lea    r14, [rsp + 0x30]
0100dbda: mov    rax, qword ptr [rcx + 0x20]
0100dbde: mov    rcx, r15
0100dbe1: mov    rdx, qword ptr [rax + 0x80]
0100dbe8: add    rdx, 0x20
0100dbec: call   0x182f60520
0100dbf1: mov    r8, rdi
0100dbf4: mov    rdx, rax
0100dbf7: mov    rcx, r14
0100dbfa: call   0x18305dd90
0100dbff: mov    rax, qword ptr [rbx + 0x20]
0100dc03: mov    rcx, qword ptr [rax + 0xc0]
0100dc0a: mov    rdx, qword ptr [rcx + 0x20]
0100dc0e: mov    rcx, r15
0100dc11: mov    rdx, qword ptr [rdx + 0x80]
0100dc18: call   0x182f60520
0100dc1d: mov    rcx, qword ptr [rbx + 0x20]
0100dc21: mov    rdi, rax
0100dc24: mov    rdx, qword ptr [rcx + 0xc0]
0100dc2b: mov    rax, qword ptr [rdx + 0x38]
0100dc2f: mov    r15, qword ptr [rdx + 0x48]
0100dc33: test   byte ptr [rax + 0x135], 1
0100dc3a: jne    0x18100dc44
0100dc3c: mov    rcx, rax
0100dc3f: call   0x182f65750
0100dc44: lea    rcx, [rbp + 0x38]
0100dc48: mov    qword ptr [rbp + 0x40], r14
0100dc4c: mov    qword ptr [rsp + 0x28], rcx
0100dc51: mov    r9, rdi
0100dc54: lea    rcx, [rbp + 0x40]
0100dc58: mov    r8, rsi
0100dc5b: mov    qword ptr [rsp + 0x20], rcx
0100dc60: mov    rdx, r15
0100dc63: mov    rcx, rax
0100dc66: call   0x182f60d00
0100dc6b: movzx  eax, byte ptr [rbp + 0x38]
0100dc6f: mov    rbx, qword ptr [rbp + 0x30]
0100dc73: mov    rsp, rbp
0100dc76: pop    r15
0100dc78: pop    r14
0100dc7a: pop    rdi
0100dc7b: pop    rsi
0100dc7c: pop    rbp
0100dc7d: ret    
0100dc7e: int3   
