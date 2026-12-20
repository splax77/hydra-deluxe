00307b40: sub    rsp, 0x28
00307b44: cmp    byte ptr [rip + 0x3c05fef], 0            ; [0x3f0db3a] (bss)
00307b4b: jne    0x180307b90
00307b4d: lea    rcx, [rip + 0x39ae484]                   ; [0x3cb5fd8] meta:UnityEngine.Application_TypeInfo
00307b54: call   0x182f609b0
00307b59: lea    rcx, [rip + 0x39e7d30]                   ; [0x3cef890] meta:GlobalVariables_TypeInfo
00307b60: call   0x182f609b0
00307b65: lea    rcx, [rip + 0x39af5e4]                   ; [0x3cb7150] meta:System.IO.Path_TypeInfo
00307b6c: call   0x182f609b0
00307b71: lea    rcx, [rip + 0x39e6d40]                   ; [0x3cee8b8] str:'Clone Hero'
00307b78: call   0x182f609b0
00307b7d: lea    rcx, [rip + 0x3994894]                   ; [0x3c9c418] str:'PlayerData'
00307b84: call   0x182f609b0
00307b89: mov    byte ptr [rip + 0x3c05faa], 1            ; [0x3f0db3a] (bss)
00307b90: mov    rax, qword ptr [rip + 0x39e7cf9]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
00307b97: cmp    dword ptr [rax + 0xe0], 0
00307b9e: jne    0x180307baf
00307ba0: mov    rcx, rax
00307ba3: call   0x182f60cf0
00307ba8: mov    rax, qword ptr [rip + 0x39e7ce1]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
00307baf: mov    rax, qword ptr [rax + 0xb8]
00307bb6: mov    qword ptr [rsp + 0x20], rbx
00307bbb: cmp    byte ptr [rax + 0x10], 0
00307bbf: jne    0x180307c00
00307bc1: xor    edx, edx
00307bc3: mov    ecx, 5
00307bc8: call   0x181baa030                              ; System.Environment$$GetFolderPath
00307bcd: mov    rcx, qword ptr [rip + 0x39af57c]         ; [0x3cb7150] meta:System.IO.Path_TypeInfo
00307bd4: mov    rbx, rax
00307bd7: cmp    dword ptr [rcx + 0xe0], 0
00307bde: jne    0x180307be5
00307be0: call   0x182f60cf0
00307be5: mov    rdx, qword ptr [rip + 0x39e6ccc]         ; [0x3cee8b8] str:'Clone Hero'
00307bec: xor    r8d, r8d
00307bef: mov    rcx, rbx
00307bf2: mov    rbx, qword ptr [rsp + 0x20]
00307bf7: add    rsp, 0x28
00307bfb: jmp    0x181b1eee0                              ; System.IO.Path$$Combine
00307c00: mov    rcx, qword ptr [rip + 0x39ae3d1]         ; [0x3cb5fd8] meta:UnityEngine.Application_TypeInfo
00307c07: cmp    dword ptr [rcx + 0xe0], 0
00307c0e: jne    0x180307c15
00307c10: call   0x182f60cf0
00307c15: xor    ecx, ecx
00307c17: call   0x182859100                              ; UnityEngine.Application$$get_dataPath
00307c1c: xor    edx, edx
00307c1e: mov    rcx, rax
00307c21: call   0x181b12690                              ; System.IO.Directory$$GetParent
00307c26: test   rax, rax
00307c29: je     0x180307c72
00307c2b: mov    r8, qword ptr [rax]
00307c2e: mov    rcx, rax
00307c31: mov    rdx, qword ptr [r8 + 0x1c0]
00307c38: call   qword ptr [r8 + 0x1b8]
00307c3f: mov    rcx, qword ptr [rip + 0x39af50a]         ; [0x3cb7150] meta:System.IO.Path_TypeInfo
00307c46: mov    rbx, rax
00307c49: cmp    dword ptr [rcx + 0xe0], 0
00307c50: jne    0x180307c57
00307c52: call   0x182f60cf0
00307c57: mov    rdx, qword ptr [rip + 0x39947ba]         ; [0x3c9c418] str:'PlayerData'
00307c5e: xor    r8d, r8d
00307c61: mov    rcx, rbx
00307c64: mov    rbx, qword ptr [rsp + 0x20]
00307c69: add    rsp, 0x28
00307c6d: jmp    0x181b1eee0                              ; System.IO.Path$$Combine
00307c72: call   0x182f60c50
00307c77: int3   
00307c78: int3   
