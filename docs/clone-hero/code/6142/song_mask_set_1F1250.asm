001f1250: mov    rdx, rcx
001f1253: movsx  ecx, r8b
001f1257: and    ecx, 0xffffffb3
001f125a: mov    r8d, 1
001f1260: shl    r8, cl
001f1263: mov    rax, qword ptr [rdx]
001f1266: and    rax, r8
001f1269: cmp    rax, r8
001f126c: je     0x1801f1271
001f126e: or     qword ptr [rdx], r8
001f1271: ret    
001f1272: int3   
