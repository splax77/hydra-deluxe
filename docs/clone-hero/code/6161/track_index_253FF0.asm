00253ff0: mov    qword ptr [rsp + 8], rbx
00253ff5: push   rdi
00253ff6: sub    rsp, 0x20
00253ffa: cmp    byte ptr [rip + 0x3cd10af], 0            ; [0x3f250b0] (bss)
00254001: movsx  edi, r8b
00254005: movsx  ebx, dl
00254008: jne    0x18025401d
0025400a: lea    rcx, [rip + 0x3a65b97]                   ; [0x3cb9ba8] meta:ˁʿʺʲʲʹˀʴʾʻʻ_TypeInfo
00254011: call   0x182f719d0
00254016: mov    byte ptr [rip + 0x3cd1093], 1            ; [0x3f250b0] (bss)
0025401d: cmp    bl, 0xff
00254020: je     0x180254058
00254022: mov    rcx, qword ptr [rip + 0x3a65b7f]         ; [0x3cb9ba8] meta:ˁʿʺʲʲʹˀʴʾʻʻ_TypeInfo
00254029: cmp    dword ptr [rcx + 0xe0], 0
00254030: jne    0x18025403e
00254032: call   0x182f71d10
00254037: mov    rcx, qword ptr [rip + 0x3a65b6a]         ; [0x3cb9ba8] meta:ˁʿʺʲʲʹˀʴʾʻʻ_TypeInfo
0025403e: mov    rcx, qword ptr [rcx + 0xb8]
00254045: mov    eax, edi
00254047: imul   eax, dword ptr [rcx + 0x60]
0025404b: add    eax, ebx
0025404d: mov    rbx, qword ptr [rsp + 0x30]
00254052: add    rsp, 0x20
00254056: pop    rdi
00254057: ret    
00254058: mov    rbx, qword ptr [rsp + 0x30]
0025405d: mov    eax, 0xffffffff
00254062: add    rsp, 0x20
00254066: pop    rdi
00254067: ret    
00254068: int3   
