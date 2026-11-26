0033cc90: push   rbx
0033cc92: sub    rsp, 0x30
0033cc96: cmp    byte ptr [rip + 0x3bd131e], 0            ; [0x3f0dfbb] (bss)
0033cc9d: mov    rbx, rcx
0033cca0: jne    0x18033ccb5
0033cca2: lea    rcx, [rip + 0x397f1af]                   ; [0x3cbbe58] meta:BassAudioManager_TypeInfo
0033cca9: call   0x182f609b0
0033ccae: mov    byte ptr [rip + 0x3bd1306], 1            ; [0x3f0dfbb] (bss)
0033ccb5: xor    edx, edx
0033ccb7: mov    rcx, rbx
0033ccba: call   0x18020a1b0                              ; BasePlayer$$Update
0033ccbf: mov    rax, qword ptr [rbx + 0x120]
0033ccc6: test   rax, rax
0033ccc9: je     0x18033cd9f
0033cccf: cmp    byte ptr [rax + 0xf0], 0
0033ccd6: jne    0x18033cd42
0033ccd8: cmp    byte ptr [rax + 0xf1], 0
0033ccdf: je     0x18033cd3c
0033cce1: mov    rax, qword ptr [rip + 0x397f170]         ; [0x3cbbe58] meta:BassAudioManager_TypeInfo
0033cce8: cmp    dword ptr [rax + 0xe0], 0
0033ccef: jne    0x18033cd00
0033ccf1: mov    rcx, rax
0033ccf4: call   0x182f60cf0
0033ccf9: mov    rax, qword ptr [rip + 0x397f158]         ; [0x3cbbe58] meta:BassAudioManager_TypeInfo
0033cd00: mov    rax, qword ptr [rax + 0xb8]
0033cd07: mov    rcx, qword ptr [rax + 8]
0033cd0b: test   rcx, rcx
0033cd0e: je     0x18033cd9f
0033cd14: movss  xmm0, dword ptr [rip + 0x2d270b4]        ; [0x3063dd0] flt=-1.0 i=3212836864
0033cd1c: mov    r8b, 1
0033cd1f: mov    r9d, dword ptr [rbx + 0xa0]
0033cd26: mov    dl, 6
0033cd28: mov    qword ptr [rsp + 0x28], 0
0033cd31: movss  dword ptr [rsp + 0x20], xmm0
0033cd37: call   0x18036e7a0                              ; BassAudioManager$$ˁʺʳʴʷʳʴʵʽˁʿ
0033cd3c: add    rsp, 0x30
0033cd40: pop    rbx
0033cd41: ret    
0033cd42: mov    rax, qword ptr [rip + 0x397f10f]         ; [0x3cbbe58] meta:BassAudioManager_TypeInfo
0033cd49: cmp    dword ptr [rax + 0xe0], 0
0033cd50: jne    0x18033cd61
0033cd52: mov    rcx, rax
0033cd55: call   0x182f60cf0
0033cd5a: mov    rax, qword ptr [rip + 0x397f0f7]         ; [0x3cbbe58] meta:BassAudioManager_TypeInfo
0033cd61: mov    rax, qword ptr [rax + 0xb8]
0033cd68: mov    rcx, qword ptr [rax + 8]
0033cd6c: test   rcx, rcx
0033cd6f: je     0x18033cd9f
0033cd71: movss  xmm0, dword ptr [rip + 0x2d275bb]        ; [0x3064334] flt=0.15000000596046448 i=1041865114
0033cd79: xor    r8d, r8d
0033cd7c: mov    r9d, dword ptr [rbx + 0xa0]
0033cd83: mov    dl, 6
0033cd85: mov    qword ptr [rsp + 0x28], 0
0033cd8e: movss  dword ptr [rsp + 0x20], xmm0
0033cd94: call   0x18036e7a0                              ; BassAudioManager$$ˁʺʳʴʷʳʴʵʽˁʿ
0033cd99: add    rsp, 0x30
0033cd9d: pop    rbx
0033cd9e: ret    
0033cd9f: call   0x182f60c50
0033cda4: int3   
0033cda5: int3   
