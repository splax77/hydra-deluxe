0036b440: mov    qword ptr [rsp + 8], rbx
0036b445: push   rdi
0036b446: sub    rsp, 0x20
0036b44a: cmp    byte ptr [rip + 0x3ba2c60], 0            ; [0x3f0e0b1] (bss)
0036b451: movzx  edi, dl
0036b454: mov    rbx, rcx
0036b457: jne    0x18036b484
0036b459: lea    rcx, [rip + 0x39509f8]                   ; [0x3cbbe58] meta:BassAudioManager_TypeInfo
0036b460: call   0x182f609b0
0036b465: lea    rcx, [rip + 0x392a70c]                   ; [0x3c95b78] meta:ʷʹʹʻʳʶʶʶʶˁʿ_TypeInfo
0036b46c: call   0x182f609b0
0036b471: lea    rcx, [rip + 0x3958c08]                   ; [0x3cc4080] str:'Failed to play audio'
0036b478: call   0x182f609b0
0036b47d: mov    byte ptr [rip + 0x3ba2c2d], 1            ; [0x3f0e0b1] (bss)
0036b484: cmp    byte ptr [rbx + 0x28], 0
0036b488: je     0x18036b512
0036b48e: cmp    byte ptr [rbx + 0x29], 0
0036b492: jne    0x18036b512
0036b494: test   dil, dil
0036b497: je     0x18036b4b9
0036b499: xor    r8d, r8d
0036b49c: mov    edx, 0xffffffff
0036b4a1: mov    rcx, rbx
0036b4a4: call   0x18036b590                              ; BassAudioManager$$ʽʻʳʳʳʺʶʶˀʹʳ
0036b4a9: xor    r8d, r8d
0036b4ac: mov    edx, 0xffffffff
0036b4b1: mov    rcx, rbx
0036b4b4: call   0x180364cd0                              ; BassAudioManager$$ʲʼʽʿʲʾʺʺʳˁʸ
0036b4b9: mov    rcx, qword ptr [rip + 0x392a6b8]         ; [0x3c95b78] meta:ʷʹʹʻʳʶʶʶʶˁʿ_TypeInfo
0036b4c0: mov    edi, dword ptr [rbx + 0x58]
0036b4c3: cmp    dword ptr [rcx + 0xe0], 0
0036b4ca: jne    0x18036b4d1
0036b4cc: call   0x182f60cf0
0036b4d1: xor    r8d, r8d
0036b4d4: xor    edx, edx
0036b4d6: mov    ecx, edi
0036b4d8: call   0x18024db20                              ; ʷʹʹʻʳʶʶʶʶˁʿ$$ˀʲʿˀʾʽʳʸʾʲʳ
0036b4dd: mov    rcx, qword ptr [rip + 0x3950974]         ; [0x3cbbe58] meta:BassAudioManager_TypeInfo
0036b4e4: movzx  edi, al
0036b4e7: cmp    dword ptr [rcx + 0xe0], 0
0036b4ee: jne    0x18036b4f5
0036b4f0: call   0x182f60cf0
0036b4f5: mov    rdx, qword ptr [rip + 0x3958b84]         ; [0x3cc4080] str:'Failed to play audio'
0036b4fc: xor    r8d, r8d
0036b4ff: movzx  ecx, dil
0036b503: call   0x18036d890                              ; BassAudioManager$$ˀʷʹʴʴʸʿʻʷʳʷ
0036b508: mov    word ptr [rbx + 0x38], 1
0036b50e: mov    byte ptr [rbx + 0x3a], 0
0036b512: mov    rbx, qword ptr [rsp + 0x30]
0036b517: add    rsp, 0x20
0036b51b: pop    rdi
0036b51c: ret    
0036b51d: int3   
