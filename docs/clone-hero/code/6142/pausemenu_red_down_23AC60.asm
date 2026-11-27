0023ac60: sub    rsp, 0x28
0023ac64: mov    rax, qword ptr [rcx + 0x138]
0023ac6b: test   rax, rax
0023ac6e: je     0x18023ac86
0023ac70: cmp    byte ptr [rax + 0x38], 0
0023ac74: jne    0x18023ac81
0023ac76: xor    edx, edx
0023ac78: add    rsp, 0x28
0023ac7c: jmp    0x18023ac90                              ; PauseMenu$$ʵʲʴʼʺʻʺʹˀʷʷ
0023ac81: add    rsp, 0x28
0023ac85: ret    
0023ac86: call   0x182f60c50
0023ac8b: int3   
0023ac8c: int3   
