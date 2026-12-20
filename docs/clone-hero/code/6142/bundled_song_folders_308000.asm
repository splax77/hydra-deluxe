00308000: sub    rsp, 0x28
00308004: cmp    byte ptr [rip + 0x3c05b35], 0            ; [0x3f0db40] (bss)
0030800b: jne    0x18030805c
0030800d: lea    rcx, [rip + 0x39adfc4]                   ; [0x3cb5fd8] meta:UnityEngine.Application_TypeInfo
00308014: call   0x182f609b0
00308019: lea    rcx, [rip + 0x39af130]                   ; [0x3cb7150] meta:System.IO.Path_TypeInfo
00308020: call   0x182f609b0
00308025: lea    rcx, [rip + 0x399ee5c]                   ; [0x3ca6e88] meta:string[]_TypeInfo
0030802c: call   0x182f609b0
00308031: lea    rcx, [rip + 0x398c248]                   ; [0x3c94280] meta:ʵˁʼʾʽʶʵʹʴʸʻ_TypeInfo
00308038: call   0x182f609b0
0030803d: lea    rcx, [rip + 0x39e59f4]                   ; [0x3ceda38] str:'.EncryptedSongs'
00308044: call   0x182f609b0
00308049: lea    rcx, [rip + 0x39b19a0]                   ; [0x3cb99f0] str:'songs'
00308050: call   0x182f609b0
00308055: mov    byte ptr [rip + 0x3c05ae4], 1            ; [0x3f0db40] (bss)
0030805c: mov    rcx, qword ptr [rip + 0x39adf75]         ; [0x3cb5fd8] meta:UnityEngine.Application_TypeInfo
00308063: cmp    dword ptr [rcx + 0xe0], 0
0030806a: jne    0x180308071
0030806c: call   0x182f60cf0
00308071: mov    qword ptr [rsp + 0x30], rbx
00308076: xor    ecx, ecx
00308078: mov    qword ptr [rsp + 0x20], rdi
0030807d: call   0x1828592c0                              ; UnityEngine.Application$$get_platform
00308082: mov    rcx, qword ptr [rip + 0x399edff]         ; [0x3ca6e88] meta:string[]_TypeInfo
00308089: cmp    eax, 1
0030808c: je     0x18030811a
00308092: mov    edx, 1
00308097: call   0x182f5fc80
0030809c: mov    rcx, qword ptr [rip + 0x398c1dd]         ; [0x3c94280] meta:ʵˁʼʾʽʶʵʹʴʸʻ_TypeInfo
003080a3: mov    rbx, rax
003080a6: cmp    dword ptr [rcx + 0xe0], 0
003080ad: jne    0x1803080b4
003080af: call   0x182f60cf0
003080b4: xor    ecx, ecx
003080b6: call   0x180307960                              ; ʵˁʼʾʽʶʵʹʴʸʻ$$ʴʶʾʵʻʺʻˀˁˁʷ
003080bb: mov    rcx, qword ptr [rip + 0x39af08e]         ; [0x3cb7150] meta:System.IO.Path_TypeInfo
003080c2: mov    rdi, rax
003080c5: cmp    dword ptr [rcx + 0xe0], 0
003080cc: jne    0x1803080d3
003080ce: call   0x182f60cf0
003080d3: mov    rdx, qword ptr [rip + 0x39b1916]         ; [0x3cb99f0] str:'songs'
003080da: xor    r8d, r8d
003080dd: mov    rcx, rdi
003080e0: call   0x181b1eee0                              ; System.IO.Path$$Combine
003080e5: test   rbx, rbx
003080e8: je     0x1803081b4
003080ee: cmp    dword ptr [rbx + 0x18], 0
003080f2: jbe    0x1803081ba
003080f8: mov    qword ptr [rbx + 0x20], rax
003080fc: lea    rcx, [rbx + 0x20]
00308100: mov    rdx, rax
00308103: call   0x182f5fc00
00308108: mov    rdi, qword ptr [rsp + 0x20]
0030810d: mov    rax, rbx
00308110: mov    rbx, qword ptr [rsp + 0x30]
00308115: add    rsp, 0x28
00308119: ret    
0030811a: mov    edx, 2
0030811f: call   0x182f5fc80
00308124: mov    rcx, qword ptr [rip + 0x398c155]         ; [0x3c94280] meta:ʵˁʼʾʽʶʵʹʴʸʻ_TypeInfo
0030812b: mov    rbx, rax
0030812e: cmp    dword ptr [rcx + 0xe0], 0
00308135: jne    0x18030813c
00308137: call   0x182f60cf0
0030813c: xor    ecx, ecx
0030813e: call   0x180307b40                              ; ʵˁʼʾʽʶʵʹʴʸʻ$$ʴˁʿʸʷˁʷʳʴʻʷ
00308143: mov    rcx, qword ptr [rip + 0x39af006]         ; [0x3cb7150] meta:System.IO.Path_TypeInfo
0030814a: mov    rdi, rax
0030814d: cmp    dword ptr [rcx + 0xe0], 0
00308154: jne    0x18030815b
00308156: call   0x182f60cf0
0030815b: mov    rdx, qword ptr [rip + 0x39e58d6]         ; [0x3ceda38] str:'.EncryptedSongs'
00308162: xor    r8d, r8d
00308165: mov    rcx, rdi
00308168: call   0x181b1eee0                              ; System.IO.Path$$Combine
0030816d: test   rbx, rbx
00308170: je     0x1803081b4
00308172: cmp    dword ptr [rbx + 0x18], 0
00308176: jbe    0x1803081ba
00308178: lea    rcx, [rbx + 0x20]
0030817c: mov    qword ptr [rbx + 0x20], rax
00308180: mov    rdx, rax
00308183: call   0x182f5fc00
00308188: xor    ecx, ecx
0030818a: call   0x180307960                              ; ʵˁʼʾʽʶʵʹʴʸʻ$$ʴʶʾʵʻʺʻˀˁˁʷ
0030818f: mov    rdx, qword ptr [rip + 0x39b185a]         ; [0x3cb99f0] str:'songs'
00308196: xor    r8d, r8d
00308199: mov    rcx, rax
0030819c: call   0x181b1eee0                              ; System.IO.Path$$Combine
003081a1: cmp    dword ptr [rbx + 0x18], 1
003081a5: jbe    0x1803081ba
003081a7: mov    qword ptr [rbx + 0x28], rax
003081ab: lea    rcx, [rbx + 0x28]
003081af: jmp    0x180308100
003081b4: call   0x182f60c50
003081b9: int3   
003081ba: call   0x182f60c40
003081bf: int3   
003081c0: mov    qword ptr [rsp + 0x10], rbx
003081c5: push   rdi
003081c6: sub    rsp, 0x30
003081ca: mov    rdi, rcx
003081cd: xor    edx, edx
003081cf: call   0x181b12270                              ; System.IO.Directory$$Exists
003081d4: movzx  ebx, al
003081d7: mov    byte ptr [rsp + 0x40], al
003081db: test   al, al
003081dd: jne    0x18030821a
003081df: xor    edx, edx
003081e1: mov    rcx, rdi
003081e4: call   0x181b11ef0                              ; System.IO.Directory$$CreateDirectory
003081e9: nop    
003081ea: jmp    0x18030821a
003081ec: lea    rcx, [rip + 0x39d015d]                   ; [0x3cd8350] meta:UnityEngine.Debug_TypeInfo
003081f3: call   0x182f609d0
003081f8: cmp    dword ptr [rax + 0xe0], 0
003081ff: jne    0x180308209
00308201: mov    rcx, rax
00308204: call   0x182f60cf0
00308209: xor    edx, edx
0030820b: mov    rcx, qword ptr [rsp + 0x50]
00308210: call   0x18285f4c0                              ; UnityEngine.Debug$$LogException
00308215: movzx  ebx, byte ptr [rsp + 0x40]
0030821a: movzx  eax, bl
0030821d: mov    rbx, qword ptr [rsp + 0x48]
00308222: add    rsp, 0x30
00308226: pop    rdi
00308227: ret    
00308228: int3   
