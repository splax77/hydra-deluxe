002344b0: push   rbx
002344b2: sub    rsp, 0x20
002344b6: cmp    byte ptr [rip + 0x3cd90d1], 0            ; [0x3f0d58e] (bss)
002344bd: mov    rbx, rcx
002344c0: jne    0x180234529
002344c2: lea    rcx, [rip + 0x3a5e84f]                   ; [0x3c92d18] metamethod:Method$System.Collections.Generic.Dictionary<string, string>.get_Keys()
002344c9: call   0x182f609b0
002344ce: lea    rcx, [rip + 0x3a720eb]                   ; [0x3ca65c0] metamethod:Method$System.Linq.Enumerable.ToArray<string>()
002344d5: call   0x182f609b0
002344da: lea    rcx, [rip + 0x3a82c6f]                   ; [0x3cb7150] meta:System.IO.Path_TypeInfo
002344e1: call   0x182f609b0
002344e6: lea    rcx, [rip + 0x3ad9a7b]                   ; [0x3d0df68] meta:ʲʷʽʹʺʴˀʵʽˁʻ_TypeInfo
002344ed: call   0x182f609b0
002344f2: lea    rcx, [rip + 0x3a5fd87]                   ; [0x3c94280] meta:ʵˁʼʾʽʶʵʹʴʸʻ_TypeInfo
002344f9: call   0x182f609b0
002344fe: lea    rcx, [rip + 0x3aa8c73]                   ; [0x3cdd178] str:'triedGraphicsSwitch'
00234505: call   0x182f609b0
0023450a: lea    rcx, [rip + 0x3acee2f]                   ; [0x3d03340] str:'Custom'
00234511: call   0x182f609b0
00234516: lea    rcx, [rip + 0x3aad7d3]                   ; [0x3ce1cf0] str:'Songs'
0023451d: call   0x182f609b0
00234522: mov    byte ptr [rip + 0x3cd9065], 1            ; [0x3f0d58e] (bss)
00234529: xor    ecx, ecx
0023452b: mov    qword ptr [rsp + 0x38], rdi
00234530: call   0x18012f120                              ; ʽʵʷˀʿʺʵʹʽʶˀ$$ʸʳˁʸʺʳʸʶʻˁʹ
00234535: test   rax, rax
00234538: je     0x180234785
0023453e: xor    edx, edx
00234540: mov    rcx, rax
00234543: call   0x18012f480                              ; ʽʵʷˀʿʺʵʹʽʶˀ$$ˁʴʾʳˁʲʵʾʷʲˀ
00234548: test   rax, rax
0023454b: je     0x180234785
00234551: xor    edx, edx
00234553: mov    rcx, rax
00234556: call   0x180346d00                              ; ʷʿʾʻʺʻʹʼʷʼʳ$$ʲʳˁˁʳʽʿʲʵˁʷ
0023455b: test   rax, rax
0023455e: je     0x180234785
00234564: mov    rdx, qword ptr [rip + 0x3a5e7ad]         ; [0x3c92d18] metamethod:Method$System.Collections.Generic.Dictionary<string, string>.get_Keys()
0023456b: mov    rcx, rax
0023456e: mov    qword ptr [rsp + 0x30], rsi
00234573: call   0x181367e40                              ; System.Collections.Generic.Dictionary<YamlAttributeOverrides.AttributeKey, object>$$System.Collections.Generic.IReadOnlyDictionary<TKey,TValue>.get_Keys
00234578: mov    rdx, qword ptr [rip + 0x3a72041]         ; [0x3ca65c0] metamethod:Method$System.Linq.Enumerable.ToArray<string>()
0023457f: mov    rcx, rax
00234582: call   0x18048c240                              ; System.Linq.Enumerable$$ToArray<object>
00234587: lea    rcx, [rbx + 0x90]
0023458e: mov    qword ptr [rbx + 0x90], rax
00234595: mov    rdx, rax
00234598: call   0x182f5fc00
0023459d: mov    rcx, qword ptr [rip + 0x3a5fcdc]         ; [0x3c94280] meta:ʵˁʼʾʽʶʵʹʴʸʻ_TypeInfo
002345a4: cmp    dword ptr [rcx + 0xe0], 0
002345ab: jne    0x1802345b2
002345ad: call   0x182f60cf0
002345b2: xor    ecx, ecx
002345b4: call   0x180307b40                              ; ʵˁʼʾʽʶʵʹʴʸʻ$$ʴˁʿʸʷˁʷʳʴʻʷ
002345b9: mov    rcx, qword ptr [rip + 0x3a82b90]         ; [0x3cb7150] meta:System.IO.Path_TypeInfo
002345c0: mov    rdi, rax
002345c3: cmp    dword ptr [rcx + 0xe0], 0
002345ca: jne    0x1802345d1
002345cc: call   0x182f60cf0
002345d1: mov    rdx, qword ptr [rip + 0x3aad718]         ; [0x3ce1cf0] str:'Songs'
002345d8: xor    r8d, r8d
002345db: mov    rcx, rdi
002345de: call   0x181b1eee0                              ; System.IO.Path$$Combine
002345e3: lea    rcx, [rbx + 0x150]
002345ea: mov    qword ptr [rbx + 0x150], rax
002345f1: mov    rdx, rax
002345f4: call   0x182f5fc00
002345f9: mov    rdx, qword ptr [rip + 0x3aced40]         ; [0x3d03340] str:'Custom'
00234600: xor    r8d, r8d
00234603: mov    rcx, rdi
00234606: call   0x181b1eee0                              ; System.IO.Path$$Combine
0023460b: lea    rcx, [rbx + 0x158]
00234612: mov    qword ptr [rbx + 0x158], rax
00234619: mov    rdx, rax
0023461c: call   0x182f5fc00
00234621: mov    rcx, qword ptr [rbx + 0x158]
00234628: xor    edx, edx
0023462a: call   0x1803081c0                              ; ʵˁʼʾʽʶʵʹʴʸʻ$$ʻʹʾˀʳʴʴʵʾʹʷ
0023462f: mov    rcx, qword ptr [rbx + 0x150]
00234636: xor    edx, edx
00234638: call   0x1803081c0                              ; ʵˁʼʾʽʶʵʹʴʸʻ$$ʻʹʾˀʳʴʴʵʾʹʷ
0023463d: cmp    byte ptr [rip + 0x3cd8f4f], 0            ; [0x3f0d593] (bss)
00234644: jne    0x180234665
00234646: lea    rcx, [rip + 0x3abb243]                   ; [0x3cef890] meta:GlobalVariables_TypeInfo
0023464d: call   0x182f609b0
00234652: lea    rcx, [rip + 0x3a63cc7]                   ; [0x3c98320] meta:ʹʺʽˁʽˁˀʼʶʷʼ_TypeInfo
00234659: call   0x182f609b0
0023465e: mov    byte ptr [rip + 0x3cd8f2e], 1            ; [0x3f0d593] (bss)
00234665: mov    rax, qword ptr [rip + 0x3a63cb4]         ; [0x3c98320] meta:ʹʺʽˁʽˁˀʼʶʷʼ_TypeInfo
0023466c: mov    rcx, qword ptr [rip + 0x3abb21d]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
00234673: mov    rdi, qword ptr [rbx + 0x98]
0023467a: mov    rbx, qword ptr [rbx + 0x150]
00234681: mov    r8, qword ptr [rax + 0xb8]
00234688: cmp    dword ptr [rcx + 0xe0], 0
0023468f: mov    rsi, qword ptr [r8 + 0x220]
00234696: jne    0x18023469d
00234698: call   0x182f60cf0
0023469d: xor    r9d, r9d
002346a0: mov    r8, rsi
002346a3: mov    rdx, rbx
002346a6: mov    rcx, rdi
002346a9: call   0x180237c00                              ; GlobalVariables$$ʿʸʶʺʸʳˁʳˀʽʸ
002346ae: xor    ecx, ecx
002346b0: call   0x180377fc0                              ; ʹʺʽˁʽˁˀʼʶʷʼ$$ʾʿʾʻʳʸʹʽʹʴʼ
002346b5: xor    edx, edx
002346b7: mov    rcx, rax
002346ba: call   0x181b1ab40                              ; System.IO.File$$Exists
002346bf: mov    rsi, qword ptr [rsp + 0x30]
002346c4: test   al, al
002346c6: jne    0x1802346e6
002346c8: mov    rcx, qword ptr [rip + 0x3ad9899]         ; [0x3d0df68] meta:ʲʷʽʹʺʴˀʵʽˁʻ_TypeInfo
002346cf: cmp    dword ptr [rcx + 0xe0], 0
002346d6: jne    0x1802346dd
002346d8: call   0x182f60cf0
002346dd: xor    edx, edx
002346df: xor    ecx, ecx
002346e1: call   0x182112db0                              ; ʲʷʽʹʺʴˀʵʽˁʻ$$ʷʶʿʲʾʽʷʺʳʲʵ
002346e6: xor    ecx, ecx
002346e8: call   0x1828719e0                              ; UnityEngine.Screen$$get_width
002346ed: xor    ecx, ecx
002346ef: mov    ebx, eax
002346f1: call   0x182871890                              ; UnityEngine.Screen$$get_height
002346f6: cmp    byte ptr [rip + 0x3cd8e89], 0            ; [0x3f0d586] (bss)
002346fd: mov    edi, eax
002346ff: jne    0x180234720
00234701: lea    rcx, [rip + 0x3ac2298]                   ; [0x3cf69a0] metamethod:Method$ʹʶʿʹʲʳʲʲʼʵʶ<int>.ʴʾʶʹʳʷʸˀʳʼʽ()
00234708: call   0x182f609b0
0023470d: lea    rcx, [rip + 0x3a63c0c]                   ; [0x3c98320] meta:ʹʺʽˁʽˁˀʼʶʷʼ_TypeInfo
00234714: call   0x182f609b0
00234719: mov    byte ptr [rip + 0x3cd8e66], 1            ; [0x3f0d586] (bss)
00234720: mov    rcx, qword ptr [rip + 0x3a63bf9]         ; [0x3c98320] meta:ʹʺʽˁʽˁˀʼʶʷʼ_TypeInfo
00234727: mov    rdx, qword ptr [rcx + 0xb8]
0023472e: mov    rcx, qword ptr [rdx + 0x168]
00234735: test   rcx, rcx
00234738: je     0x180234785
0023473a: mov    ecx, dword ptr [rcx + 0x10]
0023473d: test   ecx, ecx
0023473f: je     0x180234758
00234741: sub    ecx, 1
00234744: je     0x180234750
00234746: cmp    ecx, 1
00234749: jne    0x180234758
0023474b: xor    r8d, r8d
0023474e: jmp    0x18023475e
00234750: mov    r8d, 1
00234756: jmp    0x18023475e
00234758: mov    r8d, 3
0023475e: xor    r9d, r9d
00234761: mov    edx, edi
00234763: mov    ecx, ebx
00234765: call   0x182871690                              ; UnityEngine.Screen$$SetResolution
0023476a: mov    rcx, qword ptr [rip + 0x3aa8a07]         ; [0x3cdd178] str:'triedGraphicsSwitch'
00234771: xor    r8d, r8d
00234774: xor    edx, edx
00234776: mov    rdi, qword ptr [rsp + 0x38]
0023477b: add    rsp, 0x20
0023477f: pop    rbx
00234780: jmp    0x1828812d0                              ; UnityEngine.PlayerPrefs$$SetInt
00234785: call   0x182f60c50
0023478a: int3   
0023478b: int3   
