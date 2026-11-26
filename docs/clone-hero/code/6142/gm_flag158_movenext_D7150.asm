000d7150: mov    qword ptr [rsp + 0x10], rbx
000d7155: mov    qword ptr [rsp + 0x20], rsi
000d715a: mov    qword ptr [rsp + 8], rcx
000d715f: push   rdi
000d7160: push   r14
000d7162: push   r15
000d7164: sub    rsp, 0x80
000d716b: movaps xmmword ptr [rsp + 0x70], xmm6
000d7170: mov    rdi, rcx
000d7173: mov    qword ptr [rsp + 0xb0], rcx
000d717b: cmp    byte ptr [rip + 0x3e3503a], 0            ; [0x3f0c1bc] (bss)
000d7182: jne    0x1800d71c7
000d7184: lea    rcx, [rip + 0x3bd958d]                   ; [0x3cb0718] metamethod:Method$Cysharp.Threading.Tasks.CompilerServices.AsyncUniTaskMethodBuilder.AwaitUnsafeOnCompleted<UniTask.Awaiter, GameManager.ʸʴʻʿʵʴʹʳˀʴʿ>()
000d718b: call   0x182f609b0
000d7190: lea    rcx, [rip + 0x3bfef91]                   ; [0x3cd6128] metamethod:Method$UnityEngine.Component.GetComponent<BaseNeckController>()
000d7197: call   0x182f609b0
000d719c: lea    rcx, [rip + 0x3c10f05]                   ; [0x3ce80a8] meta:FadeBehaviour_TypeInfo
000d71a3: call   0x182f609b0
000d71a8: lea    rcx, [rip + 0x3bdbab9]                   ; [0x3cb2c68] meta:UnityEngine.Object_TypeInfo
000d71af: call   0x182f609b0
000d71b4: lea    rcx, [rip + 0x3c1421d]                   ; [0x3ceb3d8] meta:Cysharp.Threading.Tasks.UniTask_TypeInfo
000d71bb: call   0x182f609b0
000d71c0: mov    byte ptr [rip + 0x3e34ff5], 1            ; [0x3f0c1bc] (bss)
000d71c7: xor    ebx, ebx
000d71c9: mov    dword ptr [rsp + 0x68], ebx
000d71cd: mov    eax, dword ptr [rdi]
000d71cf: mov    r15, qword ptr [rdi + 0x18]
000d71d3: test   eax, eax
000d71d5: jne    0x1800d71f2
000d71d7: movups xmm0, xmmword ptr [rdi + 0x20]
000d71db: movaps xmmword ptr [rsp + 0x50], xmm0
000d71e0: xorps  xmm1, xmm1
000d71e3: movups xmmword ptr [rdi + 0x20], xmm1
000d71e7: mov    dword ptr [rdi], 0xffffffff
000d71ed: jmp    0x1800d731f
000d71f2: cmp    eax, 1
000d71f5: jne    0x1800d7212
000d71f7: movups xmm0, xmmword ptr [rdi + 0x20]
000d71fb: movaps xmmword ptr [rsp + 0x50], xmm0
000d7200: xorps  xmm1, xmm1
000d7203: movups xmmword ptr [rdi + 0x20], xmm1
000d7207: mov    dword ptr [rdi], 0xffffffff
000d720d: jmp    0x1800d7428
000d7212: test   r15, r15
000d7215: je     0x1800d75e5
000d721b: xor    edx, edx
000d721d: mov    rcx, r15
000d7220: call   0x1800bd520                              ; GameManager$$ʼʴʹʼʸʶʵʾˀʺʶ
000d7225: mov    rax, qword ptr [rip + 0x3c10e7c]         ; [0x3ce80a8] meta:FadeBehaviour_TypeInfo
000d722c: mov    rcx, qword ptr [rax + 0xb8]
000d7233: mov    rdx, qword ptr [rcx]
000d7236: test   rdx, rdx
000d7239: je     0x1800d75e0
000d723f: xor    r8d, r8d
000d7242: lea    rcx, [rsp + 0x50]
000d7247: call   0x180258040                              ; FadeBehaviour$$ʷʹʹʶʾʾˁʳʸʶˀ
000d724c: movups xmm6, xmmword ptr [rax]
000d724f: mov    rcx, qword ptr [rip + 0x3c14182]         ; [0x3ceb3d8] meta:Cysharp.Threading.Tasks.UniTask_TypeInfo
000d7256: cmp    dword ptr [rcx + 0xe0], 0
000d725d: jne    0x1800d7264
000d725f: call   0x182f60cf0
000d7264: movdqa xmmword ptr [rsp + 0x50], xmm6
000d726a: xor    edx, edx
000d726c: lea    rcx, [rsp + 0x50]
000d7271: call   0x182f5fc00
000d7276: movaps xmm6, xmmword ptr [rsp + 0x50]
000d727b: movdqa xmmword ptr [rsp + 0x50], xmm6
000d7281: cmp    byte ptr [rip + 0x3e34d3b], 0            ; [0x3f0bfc3] (bss)
000d7288: jne    0x1800d729d
000d728a: lea    rcx, [rip + 0x3c14147]                   ; [0x3ceb3d8] meta:Cysharp.Threading.Tasks.UniTask_TypeInfo
000d7291: call   0x182f609b0
000d7296: mov    byte ptr [rip + 0x3e34d26], 1            ; [0x3f0bfc3] (bss)
000d729d: mov    rcx, qword ptr [rip + 0x3c14134]         ; [0x3ceb3d8] meta:Cysharp.Threading.Tasks.UniTask_TypeInfo
000d72a4: cmp    dword ptr [rcx + 0xe0], 0
000d72ab: jne    0x1800d72b2
000d72ad: call   0x182f60cf0
000d72b2: cmp    byte ptr [rip + 0x3e34d12], 0            ; [0x3f0bfcb] (bss)
000d72b9: jne    0x1800d72ce
000d72bb: lea    rcx, [rip + 0x3c322fe]                   ; [0x3d095c0] meta:Cysharp.Threading.Tasks.IUniTaskSource_TypeInfo
000d72c2: call   0x182f609b0
000d72c7: mov    byte ptr [rip + 0x3e34cfd], 1            ; [0x3f0bfcb] (bss)
000d72ce: movq   r8, xmm6
000d72d3: test   r8, r8
000d72d6: je     0x1800d731f
000d72d8: xor    ecx, ecx
000d72da: pextrw r9d, xmm6, 4
000d72e0: mov    rdx, qword ptr [rip + 0x3c322d9]         ; [0x3d095c0] meta:Cysharp.Threading.Tasks.IUniTaskSource_TypeInfo
000d72e7: call   0x182c40ac0
000d72ec: test   eax, eax
000d72ee: jne    0x1800d731f
000d72f0: mov    dword ptr [rdi], ebx
000d72f2: movups xmmword ptr [rdi + 0x20], xmm6
000d72f6: lea    rcx, [rdi + 0x20]
000d72fa: xor    edx, edx
000d72fc: call   0x182f5fc00
000d7301: lea    rcx, [rdi + 8]
000d7305: mov    r9, qword ptr [rip + 0x3bd940c]          ; [0x3cb0718] metamethod:Method$Cysharp.Threading.Tasks.CompilerServices.AsyncUniTaskMethodBuilder.AwaitUnsafeOnCompleted<UniTask.Awaiter, GameManager.ʸʴʻʿʵʴʹʳˀʴʿ>()
000d730c: mov    r8, rdi
000d730f: lea    rdx, [rsp + 0x50]
000d7314: call   0x182c49d60
000d7319: nop    
000d731a: jmp    0x1800d7576
000d731f: xor    edx, edx
000d7321: lea    rcx, [rsp + 0x50]
000d7326: call   0x180064250
000d732b: mov    rcx, qword ptr [rip + 0x3c140a6]         ; [0x3ceb3d8] meta:Cysharp.Threading.Tasks.UniTask_TypeInfo
000d7332: cmp    dword ptr [rcx + 0xe0], 0
000d7339: jne    0x1800d7340
000d733b: call   0x182f60cf0
000d7340: mov    qword ptr [rsp + 0x30], rbx
000d7345: mov    byte ptr [rsp + 0x28], 0
000d734a: mov    qword ptr [rsp + 0x20], rbx
000d734f: mov    r9d, 8
000d7355: mov    r8b, 1
000d7358: mov    edx, 0xfa
000d735d: lea    rcx, [rsp + 0x50]
000d7362: call   0x18272e770                              ; Cysharp.Threading.Tasks.UniTask$$Delay
000d7367: movups xmm0, xmmword ptr [rax]
000d736a: movaps xmmword ptr [rsp + 0x50], xmm0
000d736f: xor    edx, edx
000d7371: lea    rcx, [rsp + 0x50]
000d7376: call   0x182f5fc00
000d737b: movaps xmm6, xmmword ptr [rsp + 0x50]
000d7380: movdqa xmmword ptr [rsp + 0x50], xmm6
000d7386: cmp    byte ptr [rip + 0x3e34c36], 0            ; [0x3f0bfc3] (bss)
000d738d: jne    0x1800d73a2
000d738f: lea    rcx, [rip + 0x3c14042]                   ; [0x3ceb3d8] meta:Cysharp.Threading.Tasks.UniTask_TypeInfo
000d7396: call   0x182f609b0
000d739b: mov    byte ptr [rip + 0x3e34c21], 1            ; [0x3f0bfc3] (bss)
000d73a2: mov    rcx, qword ptr [rip + 0x3c1402f]         ; [0x3ceb3d8] meta:Cysharp.Threading.Tasks.UniTask_TypeInfo
000d73a9: cmp    dword ptr [rcx + 0xe0], 0
000d73b0: jne    0x1800d73b7
000d73b2: call   0x182f60cf0
000d73b7: cmp    byte ptr [rip + 0x3e34c0d], 0            ; [0x3f0bfcb] (bss)
000d73be: jne    0x1800d73d3
000d73c0: lea    rcx, [rip + 0x3c321f9]                   ; [0x3d095c0] meta:Cysharp.Threading.Tasks.IUniTaskSource_TypeInfo
000d73c7: call   0x182f609b0
000d73cc: mov    byte ptr [rip + 0x3e34bf8], 1            ; [0x3f0bfcb] (bss)
000d73d3: movq   r8, xmm6
000d73d8: test   r8, r8
000d73db: je     0x1800d7428
000d73dd: xor    ecx, ecx
000d73df: pextrw r9d, xmm6, 4
000d73e5: mov    rdx, qword ptr [rip + 0x3c321d4]         ; [0x3d095c0] meta:Cysharp.Threading.Tasks.IUniTaskSource_TypeInfo
000d73ec: call   0x182c40ac0
000d73f1: test   eax, eax
000d73f3: jne    0x1800d7428
000d73f5: mov    dword ptr [rdi], 1
000d73fb: movups xmmword ptr [rdi + 0x20], xmm6
000d73ff: lea    rcx, [rdi + 0x20]
000d7403: xor    edx, edx
000d7405: call   0x182f5fc00
000d740a: lea    rcx, [rdi + 8]
000d740e: mov    r9, qword ptr [rip + 0x3bd9303]          ; [0x3cb0718] metamethod:Method$Cysharp.Threading.Tasks.CompilerServices.AsyncUniTaskMethodBuilder.AwaitUnsafeOnCompleted<UniTask.Awaiter, GameManager.ʸʴʻʿʵʴʹʳˀʴʿ>()
000d7415: mov    r8, rdi
000d7418: lea    rdx, [rsp + 0x50]
000d741d: call   0x182c49d60
000d7422: nop    
000d7423: jmp    0x1800d7576
000d7428: xor    edx, edx
000d742a: lea    rcx, [rsp + 0x50]
000d742f: call   0x180064250
000d7434: test   r15, r15
000d7437: je     0x1800d75db
000d743d: mov    byte ptr [r15 + 0x158], 1
000d7445: xor    edx, edx
000d7447: mov    rcx, r15
000d744a: call   0x1800b6570                              ; GameManager$$ʶʴʸʹʼʵʸʴʳʻʶ
000d744f: xor    r8d, r8d
000d7452: movss  xmm1, dword ptr [rip + 0x2f8c962]        ; [0x3063dbc] flt=1.0 i=1065353216
000d745a: xor    ecx, ecx
000d745c: call   0x1801a6ef0                              ; ʹˁʾʼʼʹʸʹʿʺʽ$$ʾˁʶʵʺʸʽʾˀʸʸ
000d7461: mov    r14, qword ptr [r15 + 0x58]
000d7465: test   r14, r14
000d7468: je     0x1800d75d6
000d746e: cmp    ebx, dword ptr [r14 + 0x18]
000d7472: jge    0x1800d74ec
000d7474: jae    0x1800d75c6
000d747a: movsxd rax, ebx
000d747d: mov    rsi, qword ptr [r14 + rax*8 + 0x20]
000d7482: mov    rcx, qword ptr [rip + 0x3bdb7df]         ; [0x3cb2c68] meta:UnityEngine.Object_TypeInfo
000d7489: cmp    dword ptr [rcx + 0xe0], 0
000d7490: jne    0x1800d7497
000d7492: call   0x182f60cf0
000d7497: xor    edx, edx
000d7499: mov    rcx, rsi
000d749c: call   0x18287fe40                              ; UnityEngine.Object$$op_Implicit
000d74a1: test   al, al
000d74a3: je     0x1800d74e8
000d74a5: test   rsi, rsi
000d74a8: je     0x1800d75d1
000d74ae: xor    edx, edx
000d74b0: mov    rcx, rsi
000d74b3: call   0x182877cc0                              ; UnityEngine.Behaviour$$get_isActiveAndEnabled
000d74b8: test   al, al
000d74ba: je     0x1800d74e8
000d74bc: mov    rdx, qword ptr [rip + 0x3bfec65]         ; [0x3cd6128] metamethod:Method$UnityEngine.Component.GetComponent<BaseNeckController>()
000d74c3: mov    rcx, rsi
000d74c6: call   0x1804674a0                              ; UnityEngine.Component$$GetComponent<object>
000d74cb: test   rax, rax
000d74ce: je     0x1800d75cc
000d74d4: mov    r8, qword ptr [rax]
000d74d7: mov    rdx, qword ptr [r8 + 0x220]
000d74de: mov    rcx, rax
000d74e1: call   qword ptr [r8 + 0x218]
000d74e8: inc    ebx
000d74ea: jmp    0x1800d746e
000d74ec: xor    r8d, r8d
000d74ef: mov    rdx, r15
000d74f2: lea    rcx, [rsp + 0x50]
000d74f7: call   0x1800bea90                              ; GameManager$$ʽʷʲʾʷʽˁʾˁʹʷ
000d74fc: movups xmm0, xmmword ptr [rax]
000d74ff: movaps xmmword ptr [rsp + 0x50], xmm0
000d7504: xor    r8d, r8d
000d7507: xor    edx, edx
000d7509: lea    rcx, [rsp + 0x50]
000d750e: call   0x18272db60                              ; Cysharp.Threading.Tasks.UniTaskExtensions$$ToCoroutine
000d7513: xor    r8d, r8d
000d7516: mov    rdx, rax
000d7519: mov    rcx, r15
000d751c: call   0x18287d480                              ; UnityEngine.MonoBehaviour$$StartCoroutine_Auto
000d7521: mov    qword ptr [r15 + 0x150], rax
000d7528: lea    rcx, [r15 + 0x150]
000d752f: mov    rdx, rax
000d7532: call   0x182f5fc00
000d7537: nop    
000d7538: mov    dword ptr [rdi], 0xfffffffe
000d753e: cmp    byte ptr [rip + 0x3e34a81], 0            ; [0x3f0bfc6] (bss)
000d7545: jne    0x1800d755a
000d7547: lea    rcx, [rip + 0x3c2fdf2]                   ; [0x3d07340] meta:Cysharp.Threading.Tasks.CompilerServices.IStateMachineRunnerPromise_TypeInfo
000d754e: call   0x182f609b0
000d7553: mov    byte ptr [rip + 0x3e34a6c], 1            ; [0x3f0bfc6] (bss)
000d755a: cmp    qword ptr [rdi + 8], 0
000d755f: je     0x1800d7576
000d7561: mov    ecx, 2
000d7566: mov    r8, qword ptr [rdi + 8]
000d756a: mov    rdx, qword ptr [rip + 0x3c2fdcf]         ; [0x3d07340] meta:Cysharp.Threading.Tasks.CompilerServices.IStateMachineRunnerPromise_TypeInfo
000d7571: call   0x182c42550
000d7576: lea    r11, [rsp + 0x80]
000d757e: mov    rbx, qword ptr [r11 + 0x28]
000d7582: mov    rsi, qword ptr [r11 + 0x38]
000d7586: movaps xmm6, xmmword ptr [rsp + 0x70]
000d758b: mov    rsp, r11
000d758e: pop    r15
000d7590: pop    r14
000d7592: pop    rdi
000d7593: ret    
000d7594: mov    rax, qword ptr [rsp + 0xb0]
000d759c: mov    dword ptr [rax], 0xfffffffe
000d75a2: mov    eax, dword ptr [rsp + 0x68]
000d75a6: dec    eax
000d75a8: movsxd rdx, eax
000d75ab: mov    rcx, qword ptr [rsp + 0xa0]
000d75b3: add    rcx, 8
000d75b7: xor    r8d, r8d
000d75ba: mov    rdx, qword ptr [rsp + rdx*8 + 0x60]
000d75bf: call   0x180063fc0
000d75c4: jmp    0x1800d7576
000d75c6: call   0x182f60c40
000d75cb: nop    
000d75cc: call   0x182f60c50
000d75d1: call   0x182f60c50
000d75d6: call   0x182f60c50
000d75db: call   0x182f60c50
000d75e0: call   0x182f60c50
000d75e5: call   0x182f60c50
000d75ea: int3   
000d75eb: int3   
