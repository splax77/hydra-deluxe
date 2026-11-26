00266340: sub    rsp, 0x28
00266344: cmp    byte ptr [rip + 0x3ca72b2], 0            ; [0x3f0d5fd] (bss)
0026634b: jne    0x18026636c
0026634d: lea    rcx, [rip + 0x3a2d894]                   ; [0x3c93be8] meta:ʵʻʾˁʸʶʿʸʸʽʾ_TypeInfo
00266354: call   0x182f609b0
00266359: lea    rcx, [rip + 0x3a619a8]                   ; [0x3cc7d08] str:'SNGPKG'
00266360: call   0x182f609b0
00266365: mov    byte ptr [rip + 0x3ca7291], 1            ; [0x3f0d5fd] (bss)
0026636c: xor    ecx, ecx
0026636e: call   0x1819a8de0                              ; System.Text.Encoding$$get_ASCII
00266373: test   rax, rax
00266376: je     0x1802663be
00266378: mov    r9, qword ptr [rax]
0026637b: mov    rcx, rax
0026637e: mov    rdx, qword ptr [rip + 0x3a61983]         ; [0x3cc7d08] str:'SNGPKG'
00266385: mov    r8, qword ptr [r9 + 0x250]
0026638c: call   qword ptr [r9 + 0x248]
00266393: mov    rcx, qword ptr [rip + 0x3a2d84e]         ; [0x3c93be8] meta:ʵʻʾˁʸʶʿʸʸʽʾ_TypeInfo
0026639a: mov    rdx, qword ptr [rcx + 0xb8]
002663a1: mov    qword ptr [rdx], rax
002663a4: mov    rdx, rax
002663a7: mov    rcx, qword ptr [rip + 0x3a2d83a]         ; [0x3c93be8] meta:ʵʻʾˁʸʶʿʸʸʽʾ_TypeInfo
002663ae: mov    rcx, qword ptr [rcx + 0xb8]
002663b5: add    rsp, 0x28
002663b9: jmp    0x182f5fc00
002663be: call   0x182f60c50
002663c3: int3   
002663c4: int3   
