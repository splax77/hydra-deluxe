021533e0: mov    qword ptr [rsp + 0x18], r8
021533e5: mov    qword ptr [rsp + 0x10], rdx
021533ea: mov    qword ptr [rsp + 8], rcx
021533ef: push   rbx
021533f0: push   rsi
021533f1: push   rdi
021533f2: push   r12
021533f4: push   r13
021533f6: push   r14
021533f8: push   r15
021533fa: sub    rsp, 0xd0
02153401: mov    rbx, r8
02153404: mov    r15, rdx
02153407: mov    r13, rcx
0215340a: cmp    byte ptr [rip + 0x1dc6270], 0            ; [0x3f19681] (bss)
02153411: jne    0x18215353e
02153417: lea    rcx, [rip + 0x1b40e5a]                   ; [0x3c94278] meta:System.Comparison<ValueTuple<int, string, string>>_TypeInfo
0215341e: call   0x182f609b0
02153423: lea    rcx, [rip + 0x1baa8a6]                   ; [0x3cfdcd0] meta:System.IDisposable_TypeInfo
0215342a: call   0x182f609b0
0215342f: lea    rcx, [rip + 0x1b7d1ba]                   ; [0x3cd05f0] meta:System.Collections.Generic.IEnumerable<string>_TypeInfo
02153436: call   0x182f609b0
0215343b: lea    rcx, [rip + 0x1b83cce]                   ; [0x3cd7110] meta:System.Collections.Generic.IEnumerator<string>_TypeInfo
02153442: call   0x182f609b0
02153447: lea    rcx, [rip + 0x1babdb2]                   ; [0x3cff200] meta:System.Collections.IEnumerator_TypeInfo
0215344e: call   0x182f609b0
02153453: lea    rcx, [rip + 0x1b8b866]                   ; [0x3cdecc0] meta:System.Collections.Generic.IReadOnlyCollection<string>_TypeInfo
0215345a: call   0x182f609b0
0215345f: lea    rcx, [rip + 0x1bbb2d2]                   ; [0x3d0e738] meta:int_TypeInfo
02153466: call   0x182f609b0
0215346b: lea    rcx, [rip + 0x1baae76]                   ; [0x3cfe2e8] metamethod:Method$System.Collections.Generic.List<ValueTuple<int, string, string>>.Add()
02153472: call   0x182f609b0
02153477: lea    rcx, [rip + 0x1b64c02]                   ; [0x3cb8080] metamethod:Method$System.Collections.Generic.List<string>.Add()
0215347e: call   0x182f609b0
02153483: lea    rcx, [rip + 0x1baaf1e]                   ; [0x3cfe3a8] metamethod:Method$System.Collections.Generic.List<ValueTuple<int, string, string>>.Sort()
0215348a: call   0x182f609b0
0215348f: lea    rcx, [rip + 0x1b65522]                   ; [0x3cb89b8] metamethod:Method$System.Collections.Generic.List<string>.ToArray()
02153496: call   0x182f609b0
0215349b: lea    rcx, [rip + 0x1baad8e]                   ; [0x3cfe230] metamethod:Method$System.Collections.Generic.List<ValueTuple<int, string, string>>..ctor()
021534a2: call   0x182f609b0
021534a7: lea    rcx, [rip + 0x1b649ba]                   ; [0x3cb7e68] metamethod:Method$System.Collections.Generic.List<string>..ctor()
021534ae: call   0x182f609b0
021534b3: lea    rcx, [rip + 0x1baaf9e]                   ; [0x3cfe458] metamethod:Method$System.Collections.Generic.List<ValueTuple<int, string, string>>.get_Count()
021534ba: call   0x182f609b0
021534bf: lea    rcx, [rip + 0x1bab052]                   ; [0x3cfe518] metamethod:Method$System.Collections.Generic.List<ValueTuple<int, string, string>>.get_Item()
021534c6: call   0x182f609b0
021534cb: lea    rcx, [rip + 0x1b91dee]                   ; [0x3ce52c0] meta:System.Collections.Generic.List<ValueTuple<int, string, string>>_TypeInfo
021534d2: call   0x182f609b0
021534d7: lea    rcx, [rip + 0x1b9cdf2]                   ; [0x3cf02d0] meta:System.Collections.Generic.List<string>_TypeInfo
021534de: call   0x182f609b0
021534e3: lea    rcx, [rip + 0x1babde6]                   ; [0x3cff2d0] metamethod:Method$ʾʻʶʳʼʶʼʵʺʳʳ<string>.ʸʾʵʽʳʾʾʻʷʲʽ()
021534ea: call   0x182f609b0
021534ef: lea    rcx, [rip + 0x1babf52]                   ; [0x3cff448] metamethod:Method$ʾʻʶʳʼʶʼʵʺʳʳ<string>.ʼˀˁʷʲʶʾʷʽʵʸ()
021534f6: call   0x182f609b0
021534fb: lea    rcx, [rip + 0x1b840ee]                   ; [0x3cd75f0] metamethod:Method$ʵˁʵʵʵʳʴʹʴʽʸ.<>c.ʳʺʲʸʻʺʹˁʻʹʲ()
02153502: call   0x182f609b0
02153507: lea    rcx, [rip + 0x1bad5aa]                   ; [0x3d00ab8] meta:ʵˁʵʵʵʳʴʹʴʽʸ.<>c_TypeInfo
0215350e: call   0x182f609b0
02153513: lea    rcx, [rip + 0x1b96746]                   ; [0x3ce9c60] metamethod:Method$System.ValueTuple<int, string, string>..ctor()
0215351a: call   0x182f609b0
0215351f: lea    rcx, [rip + 0x1bb71b2]                   ; [0x3d0a6d8] str:'{0}{1}'
02153526: call   0x182f609b0
0215352b: lea    rcx, [rip + 0x1b6093e]                   ; [0x3cb3e70] str:''
02153532: call   0x182f609b0
02153537: mov    byte ptr [rip + 0x1dc6143], 1            ; [0x3f19681] (bss)
0215353e: xor    esi, esi
02153540: mov    qword ptr [rsp + 0x50], rsi
02153545: mov    dword ptr [rsp + 0x34], esi
02153549: test   r15, r15
0215354c: je     0x182153b3a
02153552: cmp    byte ptr [rip + 0x1dba133], sil          ; [0x3f0d68c] (bss)
02153559: jne    0x18215357a
0215355b: lea    rcx, [rip + 0x1bb9a6e]                   ; [0x3d0cfd0] metamethod:Method$System.Array.Empty<string>()
02153562: call   0x182f609b0
02153567: lea    rcx, [rip + 0x1b3f7aa]                   ; [0x3c92d18] metamethod:Method$System.Collections.Generic.Dictionary<string, string>.get_Keys()
0215356e: call   0x182f609b0
02153573: mov    byte ptr [rip + 0x1dba112], 1            ; [0x3f0d68c] (bss)
0215357a: mov    qword ptr [rsp + 0x40], rsi
0215357f: xor    r9d, r9d
02153582: lea    r8, [rsp + 0x40]
02153587: mov    rdx, rbx
0215358a: mov    rcx, r15
0215358d: call   0x1801bd350
02153592: test   al, al
02153594: jne    0x1821535a4
02153596: mov    rcx, qword ptr [rip + 0x1bb9a33]         ; [0x3d0cfd0] metamethod:Method$System.Array.Empty<string>()
0215359d: call   0x182c41f60
021535a2: jmp    0x1821535be
021535a4: mov    rcx, qword ptr [rsp + 0x40]
021535a9: test   rcx, rcx
021535ac: je     0x182153b61
021535b2: mov    rdx, qword ptr [rip + 0x1b3f75f]         ; [0x3c92d18] metamethod:Method$System.Collections.Generic.Dictionary<string, string>.get_Keys()
021535b9: call   0x181367e40                              ; System.Collections.Generic.Dictionary<YamlAttributeOverrides.AttributeKey, object>$$System.Collections.Generic.IReadOnlyDictionary<TKey,TValue>.get_Keys
021535be: mov    rbx, rax
021535c1: test   rax, rax
021535c4: je     0x182153b3a
021535ca: mov    r9, qword ptr [rip + 0x1b8b6ef]          ; [0x3cdecc0] meta:System.Collections.Generic.IReadOnlyCollection<string>_TypeInfo
021535d1: mov    r10, qword ptr [rax]
021535d4: movzx  edx, word ptr [r10 + 0x12e]
021535dc: cmp    si, dx
021535df: jae    0x182153608
021535e1: movzx  ecx, si
021535e4: mov    r8, qword ptr [r10 + 0xb0]
021535eb: nop    dword ptr [rax + rax]
021535f0: movzx  eax, cx
021535f3: add    rax, rax
021535f6: cmp    qword ptr [r8 + rax*8], r9
021535fa: je     0x1821537da
02153600: inc    cx
02153603: cmp    cx, dx
02153606: jb     0x1821535f0
02153608: xor    r8d, r8d
0215360b: mov    rdx, r9
0215360e: mov    rcx, rbx
02153611: call   0x182f65070
02153616: mov    rdx, qword ptr [rax + 8]
0215361a: mov    rcx, rbx
0215361d: call   qword ptr [rax]
0215361f: test   eax, eax
02153621: je     0x182153b36
02153627: mov    rcx, qword ptr [rip + 0x1b91c92]         ; [0x3ce52c0] meta:System.Collections.Generic.List<ValueTuple<int, string, string>>_TypeInfo
0215362e: call   0x182f60c00
02153633: mov    rdi, rax
02153636: mov    qword ptr [rsp + 0x88], rax
0215363e: mov    rdx, qword ptr [rip + 0x1baabeb]         ; [0x3cfe230] metamethod:Method$System.Collections.Generic.List<ValueTuple<int, string, string>>..ctor()
02153645: mov    rcx, rax
02153648: call   0x180706cb0                              ; System.Collections.Generic.LowLevelList<__Il2CppFullySharedGenericType>$$.ctor
0215364d: mov    r12, rdi
02153650: mov    qword ptr [rsp + 0x80], rdi
02153658: xor    ecx, ecx
0215365a: mov    r8, rbx
0215365d: mov    rdx, qword ptr [rip + 0x1b7cf8c]         ; [0x3cd05f0] meta:System.Collections.Generic.IEnumerable<string>_TypeInfo
02153664: call   0x182c44210
02153669: mov    qword ptr [rsp + 0x50], rax
0215366e: mov    qword ptr [rsp + 0x58], rsi
02153673: lea    rbx, [rsp + 0x50]
02153678: mov    qword ptr [rsp + 0x60], rbx
0215367d: nop    dword ptr [rax]
02153680: mov    r8, qword ptr [rsp + 0x50]
02153685: test   r8, r8
02153688: je     0x182153b55
0215368e: xor    ecx, ecx
02153690: mov    rdx, qword ptr [rip + 0x1babb69]         ; [0x3cff200] meta:System.Collections.IEnumerator_TypeInfo
02153697: call   0x182c44210
0215369c: test   al, al
0215369e: je     0x1821538bb
021536a4: mov    rdi, qword ptr [rsp + 0x50]
021536a9: test   rdi, rdi
021536ac: je     0x182153b50
021536b2: mov    r9, qword ptr [rip + 0x1b83a57]          ; [0x3cd7110] meta:System.Collections.Generic.IEnumerator<string>_TypeInfo
021536b9: mov    r10, qword ptr [rdi]
021536bc: movzx  edx, word ptr [r10 + 0x12e]
021536c4: cmp    si, dx
021536c7: jae    0x1821536f8
021536c9: movzx  eax, si
021536cc: mov    r8, qword ptr [r10 + 0xb0]
021536d3: nop    dword ptr [rax]
021536d7: nop    word ptr [rax + rax]
021536e0: movzx  ecx, ax
021536e3: add    rcx, rcx
021536e6: cmp    qword ptr [r8 + rcx*8], r9
021536ea: je     0x1821537f7
021536f0: inc    ax
021536f3: cmp    ax, dx
021536f6: jb     0x1821536e0
021536f8: xor    r8d, r8d
021536fb: mov    rdx, r9
021536fe: mov    rcx, rdi
02153701: call   0x182f65070
02153706: mov    rdx, qword ptr [rax + 8]
0215370a: mov    rcx, rdi
0215370d: call   qword ptr [rax]
0215370f: mov    rdi, rax
02153712: test   rax, rax
02153715: je     0x182153b4b
0215371b: xor    r8d, r8d
0215371e: mov    rdx, qword ptr [r13 + 0x10]
02153722: mov    rcx, rax
02153725: call   0x181988830                              ; System.String$$StartsWith
0215372a: test   al, al
0215372c: je     0x182153680
02153732: mov    rax, qword ptr [r13 + 0x10]
02153736: test   rax, rax
02153739: je     0x182153b46
0215373f: movsxd r14, dword ptr [rax + 0x10]
02153743: cmp    byte ptr [rip + 0x1dba919], 0            ; [0x3f0e063] (bss)
0215374a: jne    0x18215375f
0215374c: lea    rcx, [rip + 0x1b4de55]                   ; [0x3ca15a8] metamethod:Method$System.ReadOnlySpan<char>..ctor()
02153753: call   0x182f609b0
02153758: mov    byte ptr [rip + 0x1dba904], 1            ; [0x3f0e063] (bss)
0215375f: cmp    r14d, dword ptr [rdi + 0x10]
02153763: jbe    0x182153771
02153765: xor    edx, edx
02153767: mov    ecx, 0x18
0215376c: call   0x181b754f0                              ; System.ThrowHelper$$ThrowArgumentOutOfRangeException
02153771: xor    edx, edx
02153773: mov    rcx, rdi
02153776: call   0x1819829d0                              ; System.String$$GetRawStringData
0215377b: mov    dword ptr [rsp + 0x9c], esi
02153782: lea    rax, [rax + r14*2]
02153786: mov    qword ptr [rsp + 0x90], rax
0215378e: mov    eax, dword ptr [rdi + 0x10]
02153791: sub    eax, r14d
02153794: mov    dword ptr [rsp + 0x98], eax
0215379b: movaps xmm0, xmmword ptr [rsp + 0x90]
021537a3: movdqa xmmword ptr [rsp + 0x40], xmm0
021537a9: xor    r8d, r8d
021537ac: lea    rdx, [rsp + 0x34]
021537b1: lea    rcx, [rsp + 0x40]
021537b6: call   0x181b4f510                              ; System.Int32$$TryParse
021537bb: mov    r8, rdi
021537be: mov    rdx, qword ptr [rsp + 0x120]
021537c6: test   al, al
021537c8: jne    0x182153814
021537ca: xor    r9d, r9d
021537cd: mov    rcx, r15
021537d0: call   0x182164b30                              ; ʼʿʺʿʹʳʹʶʹʹʼ$$ʳˀʸʿʴʵˁʴʵʳʿ
021537d5: jmp    0x182153680
021537da: movzx  ecx, cx
021537dd: add    rcx, rcx
021537e0: movsxd rax, dword ptr [r8 + rcx*8 + 8]
021537e5: shl    rax, 4
021537e9: add    rax, 0x138
021537ef: add    rax, r10
021537f2: jmp    0x182153616
021537f7: movzx  ecx, ax
021537fa: add    rcx, rcx
021537fd: movsxd rax, dword ptr [r8 + rcx*8 + 8]
02153802: shl    rax, 4
02153806: add    rax, 0x138
0215380c: add    rax, r10
0215380f: jmp    0x182153706
02153814: mov    r14d, dword ptr [rsp + 0x34]
02153819: mov    r15, qword ptr [rip + 0x1b60650]         ; [0x3cb3e70] str:''
02153820: mov    qword ptr [rsp + 0x40], rsi
02153825: mov    qword ptr [rsp + 0x20], rsi
0215382a: lea    r9, [rsp + 0x40]
0215382f: mov    rcx, qword ptr [rsp + 0x118]
02153837: call   0x1801bd150
0215383c: mov    r9, qword ptr [rsp + 0x40]
02153841: test   al, al
02153843: cmove  r9, r15
02153847: xorps  xmm0, xmm0
0215384a: xor    eax, eax
0215384c: movups xmmword ptr [rsp + 0x68], xmm0
02153851: mov    qword ptr [rsp + 0x78], rax
02153856: mov    rax, qword ptr [rip + 0x1b96403]         ; [0x3ce9c60] metamethod:Method$System.ValueTuple<int, string, string>..ctor()
0215385d: mov    qword ptr [rsp + 0x20], rax
02153862: mov    r8, rdi
02153865: mov    edx, r14d
02153868: lea    rcx, [rsp + 0x68]
0215386d: call   0x180cfc6b0                              ; Grpc.Core.Status$$.ctor
02153872: test   r12, r12
02153875: je     0x182153b40
0215387b: movups xmm0, xmmword ptr [rsp + 0x68]
02153880: movaps xmmword ptr [rsp + 0xa0], xmm0
02153888: movsd  xmm1, qword ptr [rsp + 0x78]
0215388e: movsd  qword ptr [rsp + 0xb0], xmm1
02153897: mov    r8, qword ptr [rip + 0x1baaa4a]          ; [0x3cfe2e8] metamethod:Method$System.Collections.Generic.List<ValueTuple<int, string, string>>.Add()
0215389e: lea    rdx, [rsp + 0xa0]
021538a6: mov    rcx, r12
021538a9: call   0x182c8dfd0
021538ae: mov    r15, qword ptr [rsp + 0x118]
021538b6: jmp    0x182153680
021538bb: cmp    qword ptr [rbx], 0
021538bf: je     0x1821538d2
021538c1: xor    ecx, ecx
021538c3: mov    r8, qword ptr [rbx]
021538c6: mov    rdx, qword ptr [rip + 0x1baa403]         ; [0x3cfdcd0] meta:System.IDisposable_TypeInfo
021538cd: call   0x182c42550
021538d2: jmp    0x182153910
021538d4: mov    r8, qword ptr [rsp + 0x60]
021538d9: cmp    qword ptr [r8], 0
021538dd: je     0x1821538f0
021538df: xor    ecx, ecx
021538e1: mov    r8, qword ptr [r8]
021538e4: mov    rdx, qword ptr [rip + 0x1baa3e5]         ; [0x3cfdcd0] meta:System.IDisposable_TypeInfo
021538eb: call   0x182c42550
021538f0: mov    rcx, qword ptr [rsp + 0x58]
021538f5: test   rcx, rcx
021538f8: jne    0x182153b5b
021538fe: xor    esi, esi
02153900: mov    r13, qword ptr [rsp + 0x110]
02153908: mov    r12, qword ptr [rsp + 0x80]
02153910: mov    rcx, qword ptr [rip + 0x1bad1a1]         ; [0x3d00ab8] meta:ʵˁʵʵʵʳʴʹʴʽʸ.<>c_TypeInfo
02153917: cmp    dword ptr [rcx + 0xe0], 0
0215391e: jne    0x18215392c
02153920: call   0x182f60cf0
02153925: mov    rcx, qword ptr [rip + 0x1bad18c]         ; [0x3d00ab8] meta:ʵˁʵʵʵʳʴʹʴʽʸ.<>c_TypeInfo
0215392c: mov    rax, qword ptr [rcx + 0xb8]
02153933: mov    rdi, qword ptr [rax + 8]
02153937: test   rdi, rdi
0215393a: jne    0x1821539aa
0215393c: cmp    dword ptr [rcx + 0xe0], edi
02153942: jne    0x182153950
02153944: call   0x182f60cf0
02153949: mov    rcx, qword ptr [rip + 0x1bad168]         ; [0x3d00ab8] meta:ʵˁʵʵʵʳʴʹʴʽʸ.<>c_TypeInfo
02153950: mov    rax, qword ptr [rcx + 0xb8]
02153957: mov    rbx, qword ptr [rax]
0215395a: mov    rcx, qword ptr [rip + 0x1b40917]         ; [0x3c94278] meta:System.Comparison<ValueTuple<int, string, string>>_TypeInfo
02153961: call   0x182f60c00
02153966: mov    rdi, rax
02153969: xor    r9d, r9d
0215396c: mov    r8, qword ptr [rip + 0x1b83c7d]          ; [0x3cd75f0] metamethod:Method$ʵˁʵʵʵʳʴʹʴʽʸ.<>c.ʳʺʲʸʻʺʹˁʻʹʲ()
02153973: mov    rdx, rbx
02153976: mov    rcx, rax
02153979: call   0x1812f3360                              ; System.Comparison<ʿʻʾʿʳʷʿʷʼʽʲ.ʽʽʾˀʼʲʿʴʶˀʺ>$$.ctor
0215397e: mov    rax, qword ptr [rip + 0x1bad133]         ; [0x3d00ab8] meta:ʵˁʵʵʵʳʴʹʴʽʸ.<>c_TypeInfo
02153985: mov    rcx, qword ptr [rax + 0xb8]
0215398c: mov    qword ptr [rcx + 8], rdi
02153990: mov    rax, qword ptr [rip + 0x1bad121]         ; [0x3d00ab8] meta:ʵˁʵʵʵʳʴʹʴʽʸ.<>c_TypeInfo
02153997: mov    rcx, qword ptr [rax + 0xb8]
0215399e: add    rcx, 8
021539a2: mov    rdx, rdi
021539a5: call   0x182f5fc00
021539aa: test   r12, r12
021539ad: je     0x182153b3a
021539b3: xor    al, al
021539b5: mov    byte ptr [rsp + 0x30], al
021539b9: mov    r8, qword ptr [rip + 0x1baa9e8]          ; [0x3cfe3a8] metamethod:Method$System.Collections.Generic.List<ValueTuple<int, string, string>>.Sort()
021539c0: mov    rdx, rdi
021539c3: mov    rcx, r12
021539c6: call   0x18072fa40                              ; System.Collections.Generic.List<ʿʻʾʿʳʷʿʷʼʽʲ.ʽʽʾˀʼʲʿʴʶˀʺ>$$Sort
021539cb: mov    rcx, qword ptr [rip + 0x1b9c8fe]         ; [0x3cf02d0] meta:System.Collections.Generic.List<string>_TypeInfo
021539d2: call   0x182f60c00
021539d7: mov    r14, rax
021539da: mov    rdx, qword ptr [rip + 0x1b64487]         ; [0x3cb7e68] metamethod:Method$System.Collections.Generic.List<string>..ctor()
021539e1: mov    rcx, rax
021539e4: call   0x180706cb0                              ; System.Collections.Generic.LowLevelList<__Il2CppFullySharedGenericType>$$.ctor
021539e9: mov    edi, esi
021539eb: mov    eax, esi
021539ed: nop    dword ptr [rax]
021539f0: mov    rcx, qword ptr [rsp + 0x88]
021539f8: cmp    eax, dword ptr [rcx + 0x18]
021539fb: jge    0x182153adb
02153a01: mov    r9, qword ptr [rip + 0x1baab10]          ; [0x3cfe518] metamethod:Method$System.Collections.Generic.List<ValueTuple<int, string, string>>.get_Item()
02153a08: mov    r8d, edi
02153a0b: mov    rdx, r12
02153a0e: lea    rcx, [rsp + 0xa0]
02153a16: call   0x180707d00                              ; System.Collections.Generic.List<ʿʻʾʿʳʷʿʷʼʽʲ.ʽʽʾˀʼʲʿʴʶˀʺ>$$get_Item
02153a1b: mov    r15, qword ptr [rsp + 0xb0]
02153a23: cmp    dword ptr [rsp + 0xa0], edi
02153a2a: je     0x182153ab7
02153a30: mov    r9, qword ptr [rip + 0x1baaae1]          ; [0x3cfe518] metamethod:Method$System.Collections.Generic.List<ValueTuple<int, string, string>>.get_Item()
02153a37: mov    r8d, edi
02153a3a: mov    rdx, r12
02153a3d: lea    rcx, [rsp + 0x68]
02153a42: call   0x180707d00                              ; System.Collections.Generic.List<ʿʻʾʿʳʷʿʷʼʽʲ.ʽʽʾˀʼʲʿʴʶˀʺ>$$get_Item
02153a47: xor    r9d, r9d
02153a4a: mov    r8, qword ptr [rsp + 0x70]
02153a4f: mov    rdx, qword ptr [rsp + 0x120]
02153a57: mov    rcx, qword ptr [rsp + 0x118]
02153a5f: call   0x182164b30                              ; ʼʿʺʿʹʳʹʶʹʹʼ$$ʳˀʸʿʴʵˁʴʵʳʿ
02153a64: mov    rbx, qword ptr [r13 + 0x10]
02153a68: mov    dword ptr [rsp + 0x40], edi
02153a6c: lea    rdx, [rsp + 0x40]
02153a71: mov    rcx, qword ptr [rip + 0x1bbacc0]         ; [0x3d0e738] meta:int_TypeInfo
02153a78: call   0x182f5fbe0
02153a7d: mov    byte ptr [rsp + 0x30], 1
02153a82: xor    r9d, r9d
02153a85: mov    r8, rax
02153a88: mov    rdx, rbx
02153a8b: mov    rcx, qword ptr [rip + 0x1bb6c46]         ; [0x3d0a6d8] str:'{0}{1}'
02153a92: call   0x181982840                              ; System.String$$Format
02153a97: mov    r8, rax
02153a9a: mov    qword ptr [rsp + 0x20], rsi
02153a9f: mov    r9, r15
02153aa2: mov    rdx, qword ptr [rsp + 0x120]
02153aaa: mov    rcx, qword ptr [rsp + 0x118]
02153ab2: call   0x18034e560
02153ab7: test   r14, r14
02153aba: je     0x182153b3a
02153ac0: mov    r8, qword ptr [rip + 0x1b645b9]          ; [0x3cb8080] metamethod:Method$System.Collections.Generic.List<string>.Add()
02153ac7: mov    rdx, r15
02153aca: mov    rcx, r14
02153acd: call   0x182c425f0
02153ad2: inc    edi
02153ad4: mov    eax, edi
02153ad6: jmp    0x1821539f0
02153adb: test   r14, r14
02153ade: je     0x182153b3a
02153ae0: mov    rdx, qword ptr [rip + 0x1b64ed1]         ; [0x3cb89b8] metamethod:Method$System.Collections.Generic.List<string>.ToArray()
02153ae7: mov    rcx, r14
02153aea: call   0x1807069b0                              ; System.Collections.Generic.List<UserDataStore_PlayerPrefs.ControllerElementByRoleMap.Entry>$$ToArray
02153aef: mov    qword ptr [r13 + 0x20], rax
02153af3: lea    rcx, [r13 + 0x20]
02153af7: mov    rdx, rax
02153afa: call   0x182f5fc00
02153aff: mov    rdx, qword ptr [rip + 0x1b64eb2]         ; [0x3cb89b8] metamethod:Method$System.Collections.Generic.List<string>.ToArray()
02153b06: mov    rcx, r14
02153b09: call   0x1807069b0                              ; System.Collections.Generic.List<UserDataStore_PlayerPrefs.ControllerElementByRoleMap.Entry>$$ToArray
02153b0e: mov    qword ptr [r13 + 0x28], rax
02153b12: lea    rcx, [r13 + 0x28]
02153b16: mov    rdx, rax
02153b19: call   0x182f5fc00
02153b1e: movzx  eax, byte ptr [rsp + 0x30]
02153b23: add    rsp, 0xd0
02153b2a: pop    r15
02153b2c: pop    r14
02153b2e: pop    r13
02153b30: pop    r12
02153b32: pop    rdi
02153b33: pop    rsi
02153b34: pop    rbx
02153b35: ret    
02153b36: mov    al, 1
02153b38: jmp    0x182153b23
02153b3a: call   0x182f60c50
02153b3f: nop    
02153b40: call   0x182f60c50
02153b45: nop    
02153b46: call   0x182f60c50
02153b4b: call   0x182f60c50
02153b50: call   0x182f60c50
02153b55: call   0x182f60c50
02153b5a: nop    
02153b5b: call   0x182f60ce0
02153b60: int3   
02153b61: call   0x182f60c50
02153b66: int3   
02153b67: int3   
