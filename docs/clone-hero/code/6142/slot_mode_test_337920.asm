00337920: push   rbx
00337922: sub    rsp, 0x30
00337926: cmp    byte ptr [rip + 0x3bd642f], 0            ; [0x3f0dd5c] (bss)
0033792d: mov    rbx, rcx
00337930: jne    0x180337951
00337932: lea    rcx, [rip + 0x3968bc7]                   ; [0x3ca0500] meta:MIDIInputManager_TypeInfo
00337939: call   0x182f609b0
0033793e: lea    rcx, [rip + 0x397b323]                   ; [0x3cb2c68] meta:UnityEngine.Object_TypeInfo
00337945: call   0x182f609b0
0033794a: mov    byte ptr [rip + 0x3bd640b], 1            ; [0x3f0dd5c] (bss)
00337951: mov    rax, qword ptr [rbx + 0x10]
00337955: mov    qword ptr [rsp + 0x40], rbp
0033795a: mov    qword ptr [rsp + 0x48], rsi
0033795f: mov    qword ptr [rsp + 0x50], rdi
00337964: mov    qword ptr [rsp + 0x58], r14
00337969: test   rax, rax
0033796c: je     0x18033797b
0033796e: cmp    byte ptr [rax + 0xb1], 0
00337975: jne    0x180337b17
0033797b: mov    rax, qword ptr [rbx + 0x18]
0033797f: test   rax, rax
00337982: je     0x180337b1b
00337988: mov    rcx, qword ptr [rax + 0x50]
0033798c: test   rcx, rcx
0033798f: je     0x180337b1b
00337995: mov    rcx, qword ptr [rcx + 0x60]
00337999: test   rcx, rcx
0033799c: je     0x180337b1b
003379a2: xor    r14d, r14d
003379a5: mov    r9b, 1
003379a8: mov    edx, 2
003379ad: mov    qword ptr [rsp + 0x20], r14
003379b2: mov    r8d, 0x28
003379b8: call   0x181f4c8b0                              ; Rewired.Player.ControllerHelper.MapHelper$$GetFirstButtonMapWithAction
003379bd: mov    rcx, qword ptr [rbx + 0x18]
003379c1: mov    rbp, rax
003379c4: test   rcx, rcx
003379c7: je     0x180337b1b
003379cd: mov    rcx, qword ptr [rcx + 0x50]
003379d1: test   rcx, rcx
003379d4: je     0x180337b1b
003379da: mov    rcx, qword ptr [rcx + 0x60]
003379de: test   rcx, rcx
003379e1: je     0x180337b1b
003379e7: mov    r9b, 1
003379ea: mov    qword ptr [rsp + 0x20], r14
003379ef: mov    edx, 2
003379f4: mov    r8d, 0x29
003379fa: call   0x181f4c8b0                              ; Rewired.Player.ControllerHelper.MapHelper$$GetFirstButtonMapWithAction
003379ff: mov    rcx, qword ptr [rbx + 0x18]
00337a03: mov    rsi, rax
00337a06: test   rcx, rcx
00337a09: je     0x180337b1b
00337a0f: mov    rcx, qword ptr [rcx + 0x50]
00337a13: test   rcx, rcx
00337a16: je     0x180337b1b
00337a1c: mov    rcx, qword ptr [rcx + 0x60]
00337a20: test   rcx, rcx
00337a23: je     0x180337b1b
00337a29: mov    r9b, 1
00337a2c: mov    qword ptr [rsp + 0x20], r14
00337a31: mov    edx, 2
00337a36: mov    r8d, 0x2a
00337a3c: call   0x181f4c8b0                              ; Rewired.Player.ControllerHelper.MapHelper$$GetFirstButtonMapWithAction
00337a41: mov    rcx, qword ptr [rbx + 0x18]
00337a45: mov    rdi, rax
00337a48: test   rcx, rcx
00337a4b: je     0x180337b1b
00337a51: mov    rcx, qword ptr [rcx + 0x50]
00337a55: test   rcx, rcx
00337a58: je     0x180337b1b
00337a5e: mov    rcx, qword ptr [rcx + 0x60]
00337a62: test   rcx, rcx
00337a65: je     0x180337b1b
00337a6b: mov    r9b, 1
00337a6e: mov    qword ptr [rsp + 0x20], r14
00337a73: mov    edx, 2
00337a78: mov    r8d, 0x2b
00337a7e: call   0x181f4c8b0                              ; Rewired.Player.ControllerHelper.MapHelper$$GetFirstButtonMapWithAction
00337a83: test   rbp, rbp
00337a86: je     0x180337b17
00337a8c: test   rsi, rsi
00337a8f: je     0x180337b17
00337a95: test   rdi, rdi
00337a98: je     0x180337b17
00337a9a: test   rax, rax
00337a9d: je     0x180337b17
00337a9f: mov    rax, qword ptr [rip + 0x3968a5a]         ; [0x3ca0500] meta:MIDIInputManager_TypeInfo
00337aa6: mov    rcx, qword ptr [rax + 0xb8]
00337aad: mov    rdi, qword ptr [rcx]
00337ab0: mov    rcx, qword ptr [rip + 0x397b1b1]         ; [0x3cb2c68] meta:UnityEngine.Object_TypeInfo
00337ab7: cmp    dword ptr [rcx + 0xe0], r14d
00337abe: jne    0x180337ac5
00337ac0: call   0x182f60cf0
00337ac5: xor    r8d, r8d
00337ac8: xor    edx, edx
00337aca: mov    rcx, rdi
00337acd: call   0x18287fd30                              ; UnityEngine.Object$$op_Equality
00337ad2: test   al, al
00337ad4: je     0x180337af2
00337ad6: mov    al, 1
00337ad8: mov    r14, qword ptr [rsp + 0x58]
00337add: mov    rdi, qword ptr [rsp + 0x50]
00337ae2: mov    rsi, qword ptr [rsp + 0x48]
00337ae7: mov    rbp, qword ptr [rsp + 0x40]
00337aec: add    rsp, 0x30
00337af0: pop    rbx
00337af1: ret    
00337af2: mov    rax, qword ptr [rip + 0x3968a07]         ; [0x3ca0500] meta:MIDIInputManager_TypeInfo
00337af9: mov    rcx, qword ptr [rax + 0xb8]
00337b00: mov    rcx, qword ptr [rcx]
00337b03: test   rcx, rcx
00337b06: je     0x180337b1b
00337b08: xor    r8d, r8d
00337b0b: mov    rdx, rbx
00337b0e: call   0x18021f790                              ; MIDIInputManager$$ʺʷʵʾʺʻʷʺʿʽʽ
00337b13: xor    al, 1
00337b15: jmp    0x180337ad8
00337b17: xor    al, al
00337b19: jmp    0x180337ad8
00337b1b: call   0x182f60c50
00337b20: int3   
00337b21: int3   
