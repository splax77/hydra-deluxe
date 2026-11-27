01eeb1f0: mov    qword ptr [rsp + 0x10], rbx
01eeb1f5: push   rdi
01eeb1f6: sub    rsp, 0x20
01eeb1fa: cmp    byte ptr [rip + 0x202b920], 0            ; [0x3f16b21] (bss)
01eeb201: mov    edi, edx
01eeb203: mov    rbx, rcx
01eeb206: jne    0x181eeb227
01eeb208: lea    rcx, [rip + 0x1dd4e19]                   ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
01eeb20f: call   0x182f609b0
01eeb214: lea    rcx, [rip + 0x1e1e275]                   ; [0x3d09490] meta:dWvjTGzFyYdfQilbAbelKZoerJOD_TypeInfo
01eeb21b: call   0x182f609b0
01eeb220: mov    byte ptr [rip + 0x202b8fa], 1            ; [0x3f16b21] (bss)
01eeb227: mov    rcx, qword ptr [rip + 0x1e1e262]         ; [0x3d09490] meta:dWvjTGzFyYdfQilbAbelKZoerJOD_TypeInfo
01eeb22e: cmp    dword ptr [rcx + 0xe0], 0
01eeb235: jne    0x181eeb23c
01eeb237: call   0x182f60cf0
01eeb23c: xor    edx, edx
01eeb23e: mov    ecx, edi
01eeb240: call   0x181ed5b00                              ; dWvjTGzFyYdfQilbAbelKZoerJOD$$gTTKwmZBbDITWzxbtrCMeKEEgHgn
01eeb245: mov    rcx, qword ptr [rbx + 0x38]
01eeb249: test   rcx, rcx
01eeb24c: je     0x181eeb303
01eeb252: xor    edx, edx
01eeb254: call   0x181d5c350                              ; Rewired.Controller$$get_enabled
01eeb259: test   al, al
01eeb25b: je     0x181eeb274
01eeb25d: mov    rcx, qword ptr [rbx + 0x68]
01eeb261: test   rcx, rcx
01eeb264: je     0x181eeb303
01eeb26a: xor    r8d, r8d
01eeb26d: mov    edx, edi
01eeb26f: call   0x181ec4b70                              ; LJLHPwDpRmZTjvxOFPpRvggltiKt$$lLUzcDggdoCnlFRjOKzEgPePErxn
01eeb274: xor    r8d, r8d
01eeb277: mov    qword ptr [rsp + 0x30], rsi
01eeb27c: mov    edx, edi
01eeb27e: mov    rcx, rbx
01eeb281: call   0x181ee7bd0                              ; klsJZEbePNFHOElxoemRqoRxlknQ$$XfWpriAhSLmPAvMKEdenAtfoofcuA
01eeb286: xor    r8d, r8d
01eeb289: mov    edx, edi
01eeb28b: mov    rcx, rbx
01eeb28e: call   0x181ee90f0                              ; klsJZEbePNFHOElxoemRqoRxlknQ$$daBgNEbHMQeOneyBhiAdDIulsiDdB
01eeb293: mov    rax, qword ptr [rip + 0x1dd4d8e]         ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
01eeb29a: cmp    dword ptr [rax + 0xe0], 0
01eeb2a1: jne    0x181eeb2b2
01eeb2a3: mov    rcx, rax
01eeb2a6: call   0x182f60cf0
01eeb2ab: mov    rax, qword ptr [rip + 0x1dd4d76]         ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
01eeb2b2: mov    rcx, qword ptr [rip + 0x1e1e1d7]         ; [0x3d09490] meta:dWvjTGzFyYdfQilbAbelKZoerJOD_TypeInfo
01eeb2b9: mov    rax, qword ptr [rax + 0xb8]
01eeb2c0: cmp    dword ptr [rcx + 0xe0], 0
01eeb2c7: mov    esi, dword ptr [rax + 0x1b8]
01eeb2cd: jne    0x181eeb2d4
01eeb2cf: call   0x182f60cf0
01eeb2d4: xor    r8d, r8d
01eeb2d7: mov    edx, esi
01eeb2d9: mov    ecx, edi
01eeb2db: call   0x181ed5c00                              ; dWvjTGzFyYdfQilbAbelKZoerJOD$$gukxYYgirSAwqBcQsuFHHCVLVdxO
01eeb2e0: cmp    byte ptr [rbx + 0xbe], 0
01eeb2e7: mov    rsi, qword ptr [rsp + 0x30]
01eeb2ec: je     0x181eeb2f8
01eeb2ee: xor    edx, edx
01eeb2f0: mov    rcx, rbx
01eeb2f3: call   0x181eeab60                              ; klsJZEbePNFHOElxoemRqoRxlknQ$$qdAjxznRTreyABNarndmIXWrPsHn
01eeb2f8: mov    rbx, qword ptr [rsp + 0x38]
01eeb2fd: add    rsp, 0x20
01eeb301: pop    rdi
01eeb302: ret    
01eeb303: call   0x182f60c50
01eeb308: int3   
01eeb309: int3   
