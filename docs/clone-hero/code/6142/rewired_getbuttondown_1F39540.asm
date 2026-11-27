01f39540: mov    qword ptr [rsp + 8], rbx
01f39545: push   rdi
01f39546: sub    rsp, 0x30
01f3954a: cmp    byte ptr [rip + 0x1fdd909], 0            ; [0x3f16e5a] (bss)
01f39551: mov    edi, edx
01f39553: mov    rbx, rcx
01f39556: jne    0x181f3956b
01f39558: lea    rcx, [rip + 0x1d86ac9]                   ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
01f3955f: call   0x182f609b0
01f39564: mov    byte ptr [rip + 0x1fdd8ef], 1            ; [0x3f16e5a] (bss)
01f3956b: mov    r8, qword ptr [rip + 0x1d86ab6]          ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
01f39572: cmp    dword ptr [r8 + 0xe0], 0
01f3957a: jne    0x181f3958b
01f3957c: mov    rcx, r8
01f3957f: call   0x182f60cf0
01f39584: mov    r8, qword ptr [rip + 0x1d86a9d]          ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
01f3958b: mov    rcx, qword ptr [r8 + 0xb8]
01f39592: mov    eax, dword ptr [rbx + 0x3c]
01f39595: cmp    dword ptr [rcx + 0x80], eax
01f3959b: jne    0x181f395d6
01f3959d: mov    rcx, qword ptr [rbx + 0x10]
01f395a1: test   rcx, rcx
01f395a4: je     0x181f39600
01f395a6: mov    edx, dword ptr [rbx + 0x1c]
01f395a9: mov    r9b, 1
01f395ac: mov    r8d, edi
01f395af: mov    qword ptr [rsp + 0x20], 0
01f395b8: call   0x181ee8d40                              ; klsJZEbePNFHOElxoemRqoRxlknQ$$cSTSxlGBBmhHmkctaqKVaKhJCNhU
01f395bd: test   rax, rax
01f395c0: je     0x181f395f3
01f395c2: xor    edx, edx
01f395c4: mov    rcx, rax
01f395c7: mov    rbx, qword ptr [rsp + 0x40]
01f395cc: add    rsp, 0x30
01f395d0: pop    rdi
01f395d1: jmp    0x181ecff20                              ; VoheiydCIUDtmaKfEQYRZBpvhuPMb$$TYaioTucFTNhYuCNPubtDGrpuWhk
01f395d6: cmp    dword ptr [r8 + 0xe0], 0
01f395de: mov    ebx, eax
01f395e0: jne    0x181f395ea
01f395e2: mov    rcx, r8
01f395e5: call   0x182f60cf0
01f395ea: xor    edx, edx
01f395ec: mov    ecx, ebx
01f395ee: call   0x181f6d430                              ; Rewired.ReInput$$CheckInitialized
01f395f3: mov    rbx, qword ptr [rsp + 0x40]
01f395f8: xor    al, al
01f395fa: add    rsp, 0x30
01f395fe: pop    rdi
01f395ff: ret    
01f39600: call   0x182f60c50
01f39605: int3   
01f39606: int3   
