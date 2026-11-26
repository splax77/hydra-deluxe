003681a0: mov    qword ptr [rsp + 0x10], rbx
003681a5: push   rsi
003681a6: sub    rsp, 0x20
003681aa: cmp    byte ptr [rip + 0x3ba5f08], 0            ; [0x3f0e0b9] (bss)
003681b1: movzx  esi, dl
003681b4: mov    rbx, rcx
003681b7: jne    0x1803681f0
003681b9: lea    rcx, [rip + 0x3953c98]                   ; [0x3cbbe58] meta:BassAudioManager_TypeInfo
003681c0: call   0x182f609b0
003681c5: lea    rcx, [rip + 0x392d9ac]                   ; [0x3c95b78] meta:ʷʹʹʻʳʶʶʶʶˁʿ_TypeInfo
003681cc: call   0x182f609b0
003681d1: lea    rcx, [rip + 0x395d768]                   ; [0x3cc5940] str:'Failed to set position'
003681d8: call   0x182f609b0
003681dd: lea    rcx, [rip + 0x395bc5c]                   ; [0x3cc3e40] str:'Failed to pause audio'
003681e4: call   0x182f609b0
003681e9: mov    byte ptr [rip + 0x3ba5ec9], 1            ; [0x3f0e0b9] (bss)
003681f0: cmp    byte ptr [rbx + 0x28], 0
003681f4: je     0x1803682ac
003681fa: cmp    byte ptr [rbx + 0x39], 0
003681fe: jne    0x1803682ac
00368204: mov    qword ptr [rsp + 0x30], rdi
00368209: xor    edx, edx
0036820b: mov    rcx, rbx
0036820e: call   0x180365f10                              ; BassAudioManager$$ʴʴʳʶʺʴʾʲʸʶˀ
00368213: mov    edi, dword ptr [rbx + 0x58]
00368216: movsd  qword ptr [rbx + 0x90], xmm0
0036821e: mov    rcx, qword ptr [rip + 0x392d953]         ; [0x3c95b78] meta:ʷʹʹʻʳʶʶʶʶˁʿ_TypeInfo
00368225: cmp    dword ptr [rcx + 0xe0], 0
0036822c: jne    0x180368233
0036822e: call   0x182f60cf0
00368233: xor    edx, edx
00368235: mov    ecx, edi
00368237: call   0x180247ba0                              ; ʷʹʹʻʳʶʶʶʶˁʿ$$ʷʹʻʶˁʻˀʽʴʹʽ
0036823c: mov    rcx, qword ptr [rip + 0x3953c15]         ; [0x3cbbe58] meta:BassAudioManager_TypeInfo
00368243: movzx  edi, al
00368246: cmp    dword ptr [rcx + 0xe0], 0
0036824d: jne    0x180368254
0036824f: call   0x182f60cf0
00368254: mov    rdx, qword ptr [rip + 0x395bbe5]         ; [0x3cc3e40] str:'Failed to pause audio'
0036825b: xor    r8d, r8d
0036825e: movzx  ecx, dil
00368262: call   0x18036d890                              ; BassAudioManager$$ˀʷʹʴʴʸʿʻʷʳʷ
00368267: mov    ecx, dword ptr [rbx + 0x58]
0036826a: xor    r9d, r9d
0036826d: xor    r8d, r8d
00368270: xor    edx, edx
00368272: call   0x180245c80                              ; ʷʹʹʻʳʶʶʶʶˁʿ$$ʴʿʹʲʴʷʶˁʶˁʺ
00368277: mov    rdx, qword ptr [rip + 0x395d6c2]         ; [0x3cc5940] str:'Failed to set position'
0036827e: xor    r8d, r8d
00368281: movzx  ecx, al
00368284: call   0x18036d890                              ; BassAudioManager$$ˀʷʹʴʴʸʿʻʷʳʷ
00368289: mov    rdi, qword ptr [rsp + 0x30]
0036828e: mov    word ptr [rbx + 0x38], 0x100
00368294: test   sil, sil
00368297: je     0x1803682ac
00368299: movsd  xmm1, qword ptr [rbx + 0x90]
003682a1: xor    r8d, r8d
003682a4: mov    rcx, rbx
003682a7: call   0x180368d10                              ; BassAudioManager$$ʹʻˀʳʿʸʾʿʳʼʵ
003682ac: mov    rbx, qword ptr [rsp + 0x38]
003682b1: add    rsp, 0x20
003682b5: pop    rsi
003682b6: ret    
003682b7: int3   
