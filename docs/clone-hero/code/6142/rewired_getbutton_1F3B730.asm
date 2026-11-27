01f3b730: mov    qword ptr [rsp + 8], rbx
01f3b735: push   rdi
01f3b736: sub    rsp, 0x30
01f3b73a: cmp    byte ptr [rip + 0x1fdb717], 0            ; [0x3f16e58] (bss)
01f3b741: mov    edi, edx
01f3b743: mov    rbx, rcx
01f3b746: jne    0x181f3b75b
01f3b748: lea    rcx, [rip + 0x1d848d9]                   ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
01f3b74f: call   0x182f609b0
01f3b754: mov    byte ptr [rip + 0x1fdb6fd], 1            ; [0x3f16e58] (bss)
01f3b75b: mov    r8, qword ptr [rip + 0x1d848c6]          ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
01f3b762: cmp    dword ptr [r8 + 0xe0], 0
01f3b76a: jne    0x181f3b77b
01f3b76c: mov    rcx, r8
01f3b76f: call   0x182f60cf0
01f3b774: mov    r8, qword ptr [rip + 0x1d848ad]          ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
01f3b77b: mov    rcx, qword ptr [r8 + 0xb8]
01f3b782: mov    eax, dword ptr [rbx + 0x3c]
01f3b785: cmp    dword ptr [rcx + 0x80], eax
01f3b78b: jne    0x181f3b7c6
01f3b78d: mov    rcx, qword ptr [rbx + 0x10]
01f3b791: test   rcx, rcx
01f3b794: je     0x181f3b7f0
01f3b796: mov    edx, dword ptr [rbx + 0x1c]
01f3b799: mov    r9b, 1
01f3b79c: mov    r8d, edi
01f3b79f: mov    qword ptr [rsp + 0x20], 0
01f3b7a8: call   0x181ee8d40                              ; klsJZEbePNFHOElxoemRqoRxlknQ$$cSTSxlGBBmhHmkctaqKVaKhJCNhU
01f3b7ad: test   rax, rax
01f3b7b0: je     0x181f3b7e3
01f3b7b2: xor    edx, edx
01f3b7b4: mov    rcx, rax
01f3b7b7: mov    rbx, qword ptr [rsp + 0x40]
01f3b7bc: add    rsp, 0x30
01f3b7c0: pop    rdi
01f3b7c1: jmp    0x181ed12b0                              ; VoheiydCIUDtmaKfEQYRZBpvhuPMb$$ceXHPdilthxIZgPqhdKTFSuSkRrLA
01f3b7c6: cmp    dword ptr [r8 + 0xe0], 0
01f3b7ce: mov    ebx, eax
01f3b7d0: jne    0x181f3b7da
01f3b7d2: mov    rcx, r8
01f3b7d5: call   0x182f60cf0
01f3b7da: xor    edx, edx
01f3b7dc: mov    ecx, ebx
01f3b7de: call   0x181f6d430                              ; Rewired.ReInput$$CheckInitialized
01f3b7e3: mov    rbx, qword ptr [rsp + 0x40]
01f3b7e8: xor    al, al
01f3b7ea: add    rsp, 0x30
01f3b7ee: pop    rdi
01f3b7ef: ret    
01f3b7f0: call   0x182f60c50
01f3b7f5: int3   
01f3b7f6: int3   
