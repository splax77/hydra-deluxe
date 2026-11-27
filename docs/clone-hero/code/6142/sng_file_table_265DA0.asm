00265da0: mov    qword ptr [rsp + 8], rcx
00265da5: push   rbx
00265da6: push   r12
00265da8: push   r14
00265daa: sub    rsp, 0x50
00265dae: cmp    byte ptr [rip + 0x3ca7847], 0            ; [0x3f0d5fc] (bss)
00265db5: mov    r14, r8
00265db8: mov    rbx, rdx
00265dbb: mov    r12, rcx
00265dbe: jne    0x180265deb
00265dc0: lea    rcx, [rip + 0x3a37521]                   ; [0x3c9d2e8] meta:byte[]_TypeInfo
00265dc7: call   0x182f609b0
00265dcc: lea    rcx, [rip + 0x3a32af5]                   ; [0x3c988c8] metamethod:Method$System.Collections.Generic.Dictionary<string, ʵʻʾˁʸʶʿʸʸʽʾ.ʺˁʽʲʷʲʶˀˀˁʾ>.Add()
00265dd3: call   0x182f609b0
00265dd8: lea    rcx, [rip + 0x3a9a9e9]                   ; [0x3d007c8] meta:ʵʻʾˁʸʶʿʸʸʽʾ.ʺˁʽʲʷʲʶˀˀˁʾ_TypeInfo
00265ddf: call   0x182f609b0
00265de4: mov    byte ptr [rip + 0x3ca7811], 1            ; [0x3f0d5fc] (bss)
00265deb: mov    qword ptr [rsp + 0x80], rbp
00265df3: mov    qword ptr [rsp + 0x48], rsi
00265df8: mov    qword ptr [rsp + 0x40], rdi
00265dfd: mov    qword ptr [rsp + 0x38], r13
00265e02: mov    qword ptr [rsp + 0x30], r15
00265e07: test   rbx, rbx
00265e0a: je     0x180265f98
00265e10: cmp    dword ptr [rbx + 0x18], 0
00265e14: jbe    0x1802660c2
00265e1a: mov    rax, qword ptr [rbx + 0x20]
00265e1e: mov    qword ptr [rsp + 0x20], rax
00265e23: test   rax, rax
00265e26: je     0x180265f72
00265e2c: xor    r13d, r13d
00265e2f: mov    edi, 8
00265e34: cmp    edi, dword ptr [rbx + 0x18]
00265e37: jae    0x1802660c2
00265e3d: movsxd rax, edi
00265e40: movzx  esi, byte ptr [rax + rbx + 0x20]
00265e45: cmp    r14, rsi
00265e48: jb     0x180266079
00265e4e: mov    rcx, qword ptr [rip + 0x3a37493]         ; [0x3c9d2e8] meta:byte[]_TypeInfo
00265e55: mov    edx, esi
00265e57: call   0x182f5fc80
00265e5c: mov    rbp, rax
00265e5f: test   rax, rax
00265e62: je     0x180265f98
00265e68: lea    r15d, [rdi + 1]
00265e6c: cmp    r15d, dword ptr [rbx + 0x18]
00265e70: jae    0x1802660c2
00265e76: cmp    dword ptr [rax + 0x18], 0
00265e7a: jbe    0x1802660c2
00265e80: movsxd rdx, edi
00265e83: lea    rcx, [rax + 0x20]
00265e87: add    rdx, 0x21
00265e8b: mov    r8d, esi
00265e8e: add    rdx, rbx
00265e91: call   0x18305dd90
00265e96: xor    ecx, ecx
00265e98: call   0x1819a93b0                              ; System.Text.Encoding$$get_UTF8
00265e9d: test   rax, rax
00265ea0: je     0x180265f98
00265ea6: mov    r9, qword ptr [rax]
00265ea9: mov    rdx, rbp
00265eac: mov    rcx, rax
00265eaf: mov    r8, qword ptr [r9 + 0x370]
00265eb6: call   qword ptr [r9 + 0x368]
00265ebd: add    r15d, esi
00265ec0: mov    qword ptr [rsp + 0x78], rax
00265ec5: cmp    r15d, dword ptr [rbx + 0x18]
00265ec9: jae    0x1802660c2
00265ecf: movsxd rcx, r15d
00265ed2: mov    rbp, qword ptr [rcx + rbx + 0x20]
00265ed7: cmp    r14, rbp
00265eda: jb     0x180266030
00265ee0: movsxd rsi, r15d
00265ee3: add    rsi, 8
00265ee7: cmp    esi, dword ptr [rbx + 0x18]
00265eea: jae    0x1802660c2
00265ef0: mov    rsi, qword ptr [rsi + rbx + 0x20]
00265ef5: cmp    r14, rsi
00265ef8: jb     0x180265fe7
00265efe: lea    rax, [rsi + rbp]
00265f02: cmp    rax, r14
00265f05: ja     0x180265f9e
00265f0b: test   r12, r12
00265f0e: je     0x180265f98
00265f14: mov    rcx, qword ptr [rip + 0x3a9a8ad]         ; [0x3d007c8] meta:ʵʻʾˁʸʶʿʸʸʽʾ.ʺˁʽʲʷʲʶˀˀˁʾ_TypeInfo
00265f1b: mov    r12, qword ptr [r12 + 0x38]
00265f20: call   0x182f60c00
00265f25: xor    edx, edx
00265f27: mov    rcx, rax
00265f2a: mov    rdi, rax
00265f2d: call   0x180006d60                              ; System.Configuration.ConfigurationCollectionAttribute$$.ctor
00265f32: test   rdi, rdi
00265f35: je     0x180265f98
00265f37: mov    qword ptr [rdi + 0x10], rsi
00265f3b: mov    qword ptr [rdi + 0x18], rbp
00265f3f: test   r12, r12
00265f42: je     0x180265f98
00265f44: mov    r9, qword ptr [rip + 0x3a3297d]          ; [0x3c988c8] metamethod:Method$System.Collections.Generic.Dictionary<string, ʵʻʾˁʸʶʿʸʸʽʾ.ʺˁʽʲʷʲʶˀˀˁʾ>.Add()
00265f4b: mov    r8, rdi
00265f4e: mov    rdx, qword ptr [rsp + 0x78]
00265f53: mov    rcx, r12
00265f56: call   0x1813f42b0                              ; System.Collections.Generic.Dictionary<object, object>$$Add
00265f5b: mov    r12, qword ptr [rsp + 0x70]
00265f60: lea    edi, [r15 + 0x10]
00265f64: inc    r13
00265f67: cmp    r13, qword ptr [rsp + 0x20]
00265f6c: jb     0x180265e34
00265f72: mov    r15, qword ptr [rsp + 0x30]
00265f77: mov    r13, qword ptr [rsp + 0x38]
00265f7c: mov    rdi, qword ptr [rsp + 0x40]
00265f81: mov    rsi, qword ptr [rsp + 0x48]
00265f86: mov    rbp, qword ptr [rsp + 0x80]
00265f8e: add    rsp, 0x50
00265f92: pop    r14
00265f94: pop    r12
00265f96: pop    rbx
00265f97: ret    
00265f98: call   0x182f60c50
00265f9d: int3   
00265f9e: lea    rcx, [rip + 0x3a85e6b]                   ; [0x3cebe10] meta:System.FormatException_TypeInfo
00265fa5: call   0x182f609d0
00265faa: mov    rcx, rax
00265fad: call   0x182f60c00
00265fb2: lea    rcx, [rip + 0x3a64d87]                   ; [0x3ccad40] str:'File entry extends past end of sng file'
00265fb9: mov    rbx, rax
00265fbc: call   0x182f609d0
00265fc1: mov    rdx, rax
00265fc4: xor    r8d, r8d
00265fc7: mov    rcx, rbx
00265fca: call   0x181b48a40                              ; System.FormatException$$.ctor
00265fcf: lea    rcx, [rip + 0x3a9c822]                   ; [0x3d027f8] metamethod:Method$ʵʻʾˁʸʶʿʸʸʽʾ.ʿˀʶˀʲʽʺʾʳʿˁ()
00265fd6: call   0x182f609d0
00265fdb: mov    rdx, rax
00265fde: mov    rcx, rbx
00265fe1: call   0x182f60c10
00265fe6: int3   
00265fe7: lea    rcx, [rip + 0x3a85e22]                   ; [0x3cebe10] meta:System.FormatException_TypeInfo
00265fee: call   0x182f609d0
00265ff3: mov    rcx, rax
00265ff6: call   0x182f60c00
00265ffb: lea    rcx, [rip + 0x3a3c29e]                   ; [0x3ca22a0] str:'Invalid file offset'
00266002: mov    rbx, rax
00266005: call   0x182f609d0
0026600a: mov    rdx, rax
0026600d: xor    r8d, r8d
00266010: mov    rcx, rbx
00266013: call   0x181b48a40                              ; System.FormatException$$.ctor
00266018: lea    rcx, [rip + 0x3a9c7d9]                   ; [0x3d027f8] metamethod:Method$ʵʻʾˁʸʶʿʸʸʽʾ.ʿˀʶˀʲʽʺʾʳʿˁ()
0026601f: call   0x182f609d0
00266024: mov    rdx, rax
00266027: mov    rcx, rbx
0026602a: call   0x182f60c10
0026602f: int3   
00266030: lea    rcx, [rip + 0x3a85dd9]                   ; [0x3cebe10] meta:System.FormatException_TypeInfo
00266037: call   0x182f609d0
0026603c: mov    rcx, rax
0026603f: call   0x182f60c00
00266044: lea    rcx, [rip + 0x3a35d35]                   ; [0x3c9bd80] str:'Invalid File length'
0026604b: mov    rbx, rax
0026604e: call   0x182f609d0
00266053: mov    rdx, rax
00266056: xor    r8d, r8d
00266059: mov    rcx, rbx
0026605c: call   0x181b48a40                              ; System.FormatException$$.ctor
00266061: lea    rcx, [rip + 0x3a9c790]                   ; [0x3d027f8] metamethod:Method$ʵʻʾˁʸʶʿʸʸʽʾ.ʿˀʶˀʲʽʺʾʳʿˁ()
00266068: call   0x182f609d0
0026606d: mov    rdx, rax
00266070: mov    rcx, rbx
00266073: call   0x182f60c10
00266078: int3   
00266079: lea    rcx, [rip + 0x3a85d90]                   ; [0x3cebe10] meta:System.FormatException_TypeInfo
00266080: call   0x182f609d0
00266085: mov    rcx, rax
00266088: call   0x182f60c00
0026608d: lea    rcx, [rip + 0x3aa5dac]                   ; [0x3d0be40] str:'Inavlid File name length'
00266094: mov    rbx, rax
00266097: call   0x182f609d0
0026609c: mov    rdx, rax
0026609f: xor    r8d, r8d
002660a2: mov    rcx, rbx
002660a5: call   0x181b48a40                              ; System.FormatException$$.ctor
002660aa: lea    rcx, [rip + 0x3a9c747]                   ; [0x3d027f8] metamethod:Method$ʵʻʾˁʸʶʿʸʸʽʾ.ʿˀʶˀʲʽʺʾʳʿˁ()
002660b1: call   0x182f609d0
002660b6: mov    rdx, rax
002660b9: mov    rcx, rbx
002660bc: call   0x182f60c10
002660c1: int3   
002660c2: call   0x182f60c40
002660c7: int3   
002660c8: int3   
