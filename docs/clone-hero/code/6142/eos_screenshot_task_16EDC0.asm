0016edc0: mov    qword ptr [rsp + 0x10], rbx
0016edc5: mov    qword ptr [rsp + 8], rcx
0016edca: push   rsi
0016edcb: push   rdi
0016edcc: push   r14
0016edce: sub    rsp, 0x50
0016edd2: mov    rbx, rcx
0016edd5: cmp    byte ptr [rip + 0x3d9d9b2], 0            ; [0x3f0c78e] (bss)
0016eddc: jne    0x18016ee2d
0016edde: lea    rcx, [rip + 0x3b42623]                   ; [0x3cb1408] metamethod:Method$Cysharp.Threading.Tasks.CompilerServices.AsyncUniTaskMethodBuilder.AwaitUnsafeOnCompleted<YieldAwaitable.Awaiter, EndOfSong.ʸʼʺʹʸʽʸʵʲʷʷ>()
0016ede5: call   0x182f609b0
0016edea: lea    rcx, [rip + 0x3b43e77]                   ; [0x3cb2c68] meta:UnityEngine.Object_TypeInfo
0016edf1: call   0x182f609b0
0016edf6: lea    rcx, [rip + 0x3b7c5db]                   ; [0x3ceb3d8] meta:Cysharp.Threading.Tasks.UniTask_TypeInfo
0016edfd: call   0x182f609b0
0016ee02: lea    rcx, [rip + 0x3b3a04f]                   ; [0x3ca8e58] str:'screenshot_saved_body'
0016ee09: call   0x182f609b0
0016ee0e: lea    rcx, [rip + 0x3b62d83]                   ; [0x3cd1b98] str:'%filepath%'
0016ee15: call   0x182f609b0
0016ee1a: lea    rcx, [rip + 0x3b5e387]                   ; [0x3ccd1a8] str:'Screenshot Saved'
0016ee21: call   0x182f609b0
0016ee26: mov    byte ptr [rip + 0x3d9d961], 1            ; [0x3f0c78e] (bss)
0016ee2d: xor    r14d, r14d
0016ee30: mov    dword ptr [rsp + 0x80], r14d
0016ee38: mov    dword ptr [rsp + 0x88], r14d
0016ee40: mov    eax, dword ptr [rbx]
0016ee42: mov    rdi, qword ptr [rbx + 0x18]
0016ee46: test   eax, eax
0016ee48: jne    0x18016ee61
0016ee4a: mov    eax, dword ptr [rbx + 0x20]
0016ee4d: mov    dword ptr [rsp + 0x80], eax
0016ee54: xor    eax, eax
0016ee56: mov    dword ptr [rbx + 0x20], eax
0016ee59: mov    dword ptr [rbx], 0xffffffff
0016ee5f: jmp    0x18016eebd
0016ee61: xor    ecx, ecx
0016ee63: call   0x1801083c0                              ; NotificationPopups$$ʲʾʸʶʻʲʺʳʺʻʼ
0016ee68: mov    rcx, qword ptr [rip + 0x3b7c569]         ; [0x3ceb3d8] meta:Cysharp.Threading.Tasks.UniTask_TypeInfo
0016ee6f: cmp    dword ptr [rcx + 0xe0], 0
0016ee76: jne    0x18016ee7d
0016ee78: call   0x182f60cf0
0016ee7d: xor    edx, edx
0016ee7f: mov    ecx, 0xd
0016ee84: call   0x180179cd0                              ; System.Text.Rune$$UnsafeCreate
0016ee89: mov    dword ptr [rsp + 0x88], eax
0016ee90: xor    edx, edx
0016ee92: lea    rcx, [rsp + 0x88]
0016ee9a: call   0x180153bd0                              ; System.Runtime.CompilerServices.Unsafe$$ReadUnaligned<uint>
0016ee9f: mov    dword ptr [rsp + 0x80], eax
0016eea6: xor    edx, edx
0016eea8: lea    rcx, [rsp + 0x80]
0016eeb0: call   0x180006d40                              ; System.Threading.Channels.ChannelWriter<__Il2CppFullySharedGenericType>$$TryComplete
0016eeb5: test   al, al
0016eeb7: je     0x18016f05b
0016eebd: xor    edx, edx
0016eebf: lea    rcx, [rsp + 0x80]
0016eec7: call   0x180006d60                              ; System.Configuration.ConfigurationCollectionAttribute$$.ctor
0016eecc: test   rdi, rdi
0016eecf: je     0x18016f1b2
0016eed5: mov    rdx, qword ptr [rdi + 0xe8]
0016eedc: test   rdx, rdx
0016eedf: je     0x18016f1ad
0016eee5: mov    qword ptr [rsp + 0x20], r14
0016eeea: mov    r9, qword ptr [rdi + 0x28]
0016eeee: mov    r8d, dword ptr [rdi + 0xa4]
0016eef5: lea    rcx, [rsp + 0x30]
0016eefa: call   0x180253940                              ; ʽʳʿˀʿˁʵʳʾʽʶ$$ˀˀˀʷʼʿʹʽʿʿʸ
0016eeff: mov    rsi, qword ptr [rax]
0016ef02: mov    rdi, qword ptr [rax + 8]
0016ef06: mov    rcx, qword ptr [rip + 0x3b43d5b]         ; [0x3cb2c68] meta:UnityEngine.Object_TypeInfo
0016ef0d: cmp    dword ptr [rcx + 0xe0], 0
0016ef14: jne    0x18016ef1b
0016ef16: call   0x182f60cf0
0016ef1b: xor    edx, edx
0016ef1d: mov    rcx, rdi
0016ef20: call   0x18287e660                              ; UnityEngine.Object$$Destroy
0016ef25: xor    ecx, ecx
0016ef27: call   0x18012f120                              ; ʽʵʷˀʿʺʵʹʽʶˀ$$ʸʳˁʸʺʳʸʶʻˁʹ
0016ef2c: test   rax, rax
0016ef2f: je     0x18016f1a8
0016ef35: xor    r8d, r8d
0016ef38: mov    rdx, qword ptr [rip + 0x3b39f19]         ; [0x3ca8e58] str:'screenshot_saved_body'
0016ef3f: mov    rcx, rax
0016ef42: call   0x18012ee30                              ; ʽʵʷˀʿʺʵʹʽʶˀ$$ʳʵʻʾˁʷʲˀˀʻʶ
0016ef47: test   rax, rax
0016ef4a: je     0x18016f1a3
0016ef50: xor    r9d, r9d
0016ef53: mov    r8, rsi
0016ef56: mov    rdx, qword ptr [rip + 0x3b62c3b]         ; [0x3cd1b98] str:'%filepath%'
0016ef5d: mov    rcx, rax
0016ef60: call   0x181986d10                              ; System.String$$Replace
0016ef65: mov    rdi, rax
0016ef68: xor    ecx, ecx
0016ef6a: call   0x18012f120                              ; ʽʵʷˀʿʺʵʹʽʶˀ$$ʸʳˁʸʺʳʸʶʻˁʹ
0016ef6f: test   rax, rax
0016ef72: je     0x18016f19d
0016ef78: xor    r8d, r8d
0016ef7b: mov    rdx, qword ptr [rip + 0x3b5e226]         ; [0x3ccd1a8] str:'Screenshot Saved'
0016ef82: mov    rcx, rax
0016ef85: call   0x18012ee30                              ; ʽʵʷˀʿʺʵʹʽʶˀ$$ʳʵʻʾˁʷʲˀˀʻʶ
0016ef8a: mov    qword ptr [rsp + 0x20], r14
0016ef8f: movss  xmm3, dword ptr [rip + 0x2ef4e71]        ; [0x3063e08] flt=3.0 i=1077936128
0016ef97: xor    r8d, r8d
0016ef9a: mov    rdx, rdi
0016ef9d: mov    rcx, rax
0016efa0: call   0x180108660                              ; NotificationPopups$$ʶʸʲʸʸˁʵʻʼʴʽ
0016efa5: nop    
0016efa6: mov    dword ptr [rbx], 0xfffffffe
0016efac: cmp    byte ptr [rip + 0x3d9d013], 0            ; [0x3f0bfc6] (bss)
0016efb3: jne    0x18016efc8
0016efb5: lea    rcx, [rip + 0x3b98384]                   ; [0x3d07340] meta:Cysharp.Threading.Tasks.CompilerServices.IStateMachineRunnerPromise_TypeInfo
0016efbc: call   0x182f609b0
0016efc1: mov    byte ptr [rip + 0x3d9cffe], 1            ; [0x3f0bfc6] (bss)
0016efc8: cmp    qword ptr [rbx + 8], 0
0016efcd: je     0x18016f02e
0016efcf: mov    rbx, qword ptr [rbx + 8]
0016efd3: mov    r9, qword ptr [rip + 0x3b98366]          ; [0x3d07340] meta:Cysharp.Threading.Tasks.CompilerServices.IStateMachineRunnerPromise_TypeInfo
0016efda: mov    r10, qword ptr [rbx]
0016efdd: movzx  edx, word ptr [r10 + 0x12e]
0016efe5: cmp    r14w, dx
0016efe9: jae    0x18016f014
0016efeb: mov    ecx, r14d
0016efee: mov    r8, qword ptr [r10 + 0xb0]
0016eff5: nop    word ptr [rax + rax]
0016f000: movzx  eax, cx
0016f003: add    rax, rax
0016f006: cmp    qword ptr [r8 + rax*8], r9
0016f00a: je     0x18016f03c
0016f00c: inc    cx
0016f00f: cmp    cx, dx
0016f012: jb     0x18016f000
0016f014: mov    r8d, 2
0016f01a: mov    rdx, r9
0016f01d: mov    rcx, rbx
0016f020: call   0x182f65070
0016f025: mov    rdx, qword ptr [rax + 8]
0016f029: mov    rcx, rbx
0016f02c: call   qword ptr [rax]
0016f02e: mov    rbx, qword ptr [rsp + 0x78]
0016f033: add    rsp, 0x50
0016f037: pop    r14
0016f039: pop    rdi
0016f03a: pop    rsi
0016f03b: ret    
0016f03c: movzx  ecx, cx
0016f03f: add    rcx, rcx
0016f042: mov    eax, dword ptr [r8 + rcx*8 + 8]
0016f047: add    eax, 2
0016f04a: cdqe   
0016f04c: shl    rax, 4
0016f050: add    rax, 0x138
0016f056: add    rax, r10
0016f059: jmp    0x18016f025
0016f05b: mov    dword ptr [rbx], r14d
0016f05e: mov    eax, dword ptr [rsp + 0x80]
0016f065: mov    dword ptr [rbx + 0x20], eax
0016f068: mov    rdi, qword ptr [rip + 0x3b42399]         ; [0x3cb1408] metamethod:Method$Cysharp.Threading.Tasks.CompilerServices.AsyncUniTaskMethodBuilder.AwaitUnsafeOnCompleted<YieldAwaitable.Awaiter, EndOfSong.ʸʼʺʹʸʽʸʵʲʷʷ>()
0016f06f: cmp    qword ptr [rdi + 0x38], 0
0016f074: jne    0x18016f091
0016f076: lea    rcx, [rip + 0x3b982c3]                   ; [0x3d07340] meta:Cysharp.Threading.Tasks.CompilerServices.IStateMachineRunnerPromise_TypeInfo
0016f07d: call   0x182f609b0
0016f082: cmp    qword ptr [rdi + 0x38], 0
0016f087: jne    0x18016f091
0016f089: mov    rcx, rdi
0016f08c: call   0x182f657d0
0016f091: cmp    qword ptr [rbx + 8], 0
0016f096: jne    0x18016f0d6
0016f098: mov    rax, qword ptr [rdi + 0x38]
0016f09c: mov    rax, qword ptr [rax + 0x10]
0016f0a0: test   byte ptr [rax + 0x135], 1
0016f0a7: jne    0x18016f0b1
0016f0a9: mov    rcx, rax
0016f0ac: call   0x182f65750
0016f0b1: cmp    dword ptr [rax + 0xe0], 0
0016f0b8: jne    0x18016f0c2
0016f0ba: mov    rcx, rax
0016f0bd: call   0x182f60cf0
0016f0c2: mov    r8, qword ptr [rdi + 0x38]
0016f0c6: mov    r8, qword ptr [r8 + 8]
0016f0ca: lea    rdx, [rbx + 8]
0016f0ce: mov    rcx, rbx
0016f0d1: call   0x1810dbbd0                              ; Cysharp.Threading.Tasks.CompilerServices.AsyncUniTask<EndOfSong.ʸʼʺʹʸʽʸʵʲʷʷ>$$SetStateMachine
0016f0d6: mov    rbx, qword ptr [rbx + 8]
0016f0da: test   rbx, rbx
0016f0dd: je     0x18016f1b7
0016f0e3: mov    r9, qword ptr [rip + 0x3b98256]          ; [0x3d07340] meta:Cysharp.Threading.Tasks.CompilerServices.IStateMachineRunnerPromise_TypeInfo
0016f0ea: mov    r10, qword ptr [rbx]
0016f0ed: movzx  edx, word ptr [r10 + 0x12e]
0016f0f5: cmp    r14w, dx
0016f0f9: jae    0x18016f124
0016f0fb: mov    ecx, r14d
0016f0fe: mov    r8, qword ptr [r10 + 0xb0]
0016f105: nop    word ptr [rax + rax]
0016f110: movzx  eax, cx
0016f113: add    rax, rax
0016f116: cmp    qword ptr [r8 + rax*8], r9
0016f11a: je     0x18016f159
0016f11c: inc    cx
0016f11f: cmp    cx, dx
0016f122: jb     0x18016f110
0016f124: xor    r8d, r8d
0016f127: mov    rdx, r9
0016f12a: mov    rcx, rbx
0016f12d: call   0x182f65070
0016f132: mov    rdx, qword ptr [rax + 8]
0016f136: mov    rcx, rbx
0016f139: call   qword ptr [rax]
0016f13b: mov    r8, qword ptr [rdi + 0x38]
0016f13f: mov    r8, qword ptr [r8 + 0x28]
0016f143: mov    rdx, rax
0016f146: lea    rcx, [rsp + 0x80]
0016f14e: call   0x182718660                              ; Cysharp.Threading.Tasks.YieldAwaitable.Awaiter$$UnsafeOnCompleted
0016f153: nop    
0016f154: jmp    0x18016f02e
0016f159: movzx  ecx, cx
0016f15c: add    rcx, rcx
0016f15f: movsxd rax, dword ptr [r8 + rcx*8 + 8]
0016f164: shl    rax, 4
0016f168: add    rax, 0x138
0016f16e: add    rax, r10
0016f171: jmp    0x18016f132
0016f173: mov    rcx, qword ptr [rsp + 0x70]
0016f178: mov    dword ptr [rcx], 0xfffffffe
0016f17e: add    rcx, 8
0016f182: xor    r8d, r8d
0016f185: mov    rdx, qword ptr [rsp + 0x30]
0016f18a: call   0x180063fc0
0016f18f: mov    rbx, qword ptr [rsp + 0x78]
0016f194: add    rsp, 0x50
0016f198: pop    r14
0016f19a: pop    rdi
0016f19b: pop    rsi
0016f19c: ret    
0016f19d: call   0x182f60c50
0016f1a2: nop    
0016f1a3: call   0x182f60c50
0016f1a8: call   0x182f60c50
0016f1ad: call   0x182f60c50
0016f1b2: call   0x182f60c50
0016f1b7: call   0x182f60c50
0016f1bc: int3   
0016f1bd: int3   
