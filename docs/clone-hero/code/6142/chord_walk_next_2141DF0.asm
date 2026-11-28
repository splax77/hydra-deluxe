02141df0: push   rbx
02141df2: sub    rsp, 0x20
02141df6: mov    rbx, rcx
02141df9: mov    ecx, dword ptr [rcx + 0x10]
02141dfc: test   ecx, ecx
02141dfe: je     0x182141e0d
02141e00: sub    ecx, 1
02141e03: je     0x182141e56
02141e05: xor    al, al
02141e07: add    rsp, 0x20
02141e0b: pop    rbx
02141e0c: ret    
02141e0d: mov    rax, qword ptr [rbx + 8]
02141e11: test   rax, rax
02141e14: je     0x182141e3f
02141e16: cmp    qword ptr [rax + 0x18], 0
02141e1b: je     0x182141e3f
02141e1d: test   rax, rax
02141e20: je     0x182141ea9
02141e26: mov    rdx, qword ptr [rax + 0x18]
02141e2a: lea    rcx, [rbx + 8]
02141e2e: mov    qword ptr [rbx + 8], rdx
02141e32: call   0x182f5fc00
02141e37: mov    al, 1
02141e39: add    rsp, 0x20
02141e3d: pop    rbx
02141e3e: ret    
02141e3f: mov    rdx, qword ptr [rbx]
02141e42: lea    rcx, [rbx + 8]
02141e46: mov    qword ptr [rbx + 8], rdx
02141e4a: mov    dword ptr [rbx + 0x10], 1
02141e51: call   0x182f5fc00
02141e56: mov    rax, qword ptr [rbx + 8]
02141e5a: test   rax, rax
02141e5d: je     0x182141e84
02141e5f: cmp    qword ptr [rax + 0x10], 0
02141e64: je     0x182141e84
02141e66: test   rax, rax
02141e69: je     0x182141ea9
02141e6b: mov    rdx, qword ptr [rax + 0x10]
02141e6f: lea    rcx, [rbx + 8]
02141e73: mov    qword ptr [rbx + 8], rdx
02141e77: call   0x182f5fc00
02141e7c: mov    al, 1
02141e7e: add    rsp, 0x20
02141e82: pop    rbx
02141e83: ret    
02141e84: mov    rdx, qword ptr [rbx]
02141e87: lea    rcx, [rbx + 8]
02141e8b: mov    qword ptr [rbx + 8], rdx
02141e8f: mov    dword ptr [rbx + 0x10], 2
02141e96: call   0x182f5fc00
02141e9b: cmp    qword ptr [rbx + 8], 0
02141ea0: seta   al
02141ea3: add    rsp, 0x20
02141ea7: pop    rbx
02141ea8: ret    
02141ea9: call   0x182f60c50
02141eae: int3   
