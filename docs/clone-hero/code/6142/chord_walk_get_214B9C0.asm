0214b9c0: push   rbx
0214b9c2: sub    rsp, 0x20
0214b9c6: mov    qword ptr [rcx + 8], 0
0214b9ce: mov    rbx, rcx
0214b9d1: mov    qword ptr [rcx + 0x10], 0
0214b9d9: mov    qword ptr [rcx], rdx
0214b9dc: call   0x182f5fc00
0214b9e1: mov    rdx, qword ptr [rbx]
0214b9e4: lea    rcx, [rbx + 8]
0214b9e8: mov    qword ptr [rbx + 8], rdx
0214b9ec: call   0x182f5fc00
0214b9f1: mov    rax, rbx
0214b9f4: mov    dword ptr [rbx + 0x10], 0
0214b9fb: add    rsp, 0x20
0214b9ff: pop    rbx
0214ba00: ret    
0214ba01: int3   
