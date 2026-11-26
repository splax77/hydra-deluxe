00282c10: mov    rax, rsp
00282c13: mov    qword ptr [rax + 8], rcx
00282c17: push   rbx
00282c18: push   rsi
00282c19: push   rdi
00282c1a: push   r12
00282c1c: push   r13
00282c1e: push   r14
00282c20: push   r15
00282c22: sub    rsp, 0x330
00282c29: movaps xmmword ptr [rax - 0x48], xmm6
00282c2d: movaps xmmword ptr [rax - 0x58], xmm7
00282c31: movaps xmmword ptr [rax - 0x68], xmm8
00282c36: mov    r12, rcx
00282c39: cmp    byte ptr [rip + 0x3c8aaff], 0            ; [0x3f0d73f] (bss)
00282c40: jne    0x180282e75
00282c46: lea    rcx, [rip + 0x3a548c3]                   ; [0x3cd7510] meta:System.DateTime_TypeInfo
00282c4d: call   0x182f609b0
00282c52: lea    rcx, [rip + 0x3a556f7]                   ; [0x3cd8350] meta:UnityEngine.Debug_TypeInfo
00282c59: call   0x182f609b0
00282c5e: lea    rcx, [rip + 0x3a37cb3]                   ; [0x3cba918] metamethod:Method$System.Collections.Generic.HashSet.Enumerator<string>.Dispose()
00282c65: call   0x182f609b0
00282c6a: lea    rcx, [rip + 0x3a37d5f]                   ; [0x3cba9d0] metamethod:Method$System.Collections.Generic.HashSet.Enumerator<string>.MoveNext()
00282c71: call   0x182f609b0
00282c76: lea    rcx, [rip + 0x3a37e0b]                   ; [0x3cbaa88] metamethod:Method$System.Collections.Generic.HashSet.Enumerator<string>.get_Current()
00282c7d: call   0x182f609b0
00282c82: lea    rcx, [rip + 0x3a6cc07]                   ; [0x3cef890] meta:GlobalVariables_TypeInfo
00282c89: call   0x182f609b0
00282c8e: lea    rcx, [rip + 0x3a5a07b]                   ; [0x3cdcd10] metamethod:Method$System.Collections.Generic.HashSet<string>.Clear()
00282c95: call   0x182f609b0
00282c9a: lea    rcx, [rip + 0x3a5a12f]                   ; [0x3cdcdd0] metamethod:Method$System.Collections.Generic.HashSet<string>.Contains()
00282ca1: call   0x182f609b0
00282ca6: lea    rcx, [rip + 0x3a5a2a3]                   ; [0x3cdcf50] metamethod:Method$System.Collections.Generic.HashSet<string>.GetEnumerator()
00282cad: call   0x182f609b0
00282cb2: lea    rcx, [rip + 0x3a5a357]                   ; [0x3cdd010] metamethod:Method$System.Collections.Generic.HashSet<string>.Remove()
00282cb9: call   0x182f609b0
00282cbe: lea    rcx, [rip + 0x3a5a40b]                   ; [0x3cdd0d0] metamethod:Method$System.Collections.Generic.HashSet<string>.get_Count()
00282cc5: call   0x182f609b0
00282cca: lea    rcx, [rip + 0x3a7afff]                   ; [0x3cfdcd0] meta:System.IDisposable_TypeInfo
00282cd1: call   0x182f609b0
00282cd6: lea    rcx, [rip + 0x3a4d913]                   ; [0x3cd05f0] meta:System.Collections.Generic.IEnumerable<string>_TypeInfo
00282cdd: call   0x182f609b0
00282ce2: lea    rcx, [rip + 0x3a54427]                   ; [0x3cd7110] meta:System.Collections.Generic.IEnumerator<string>_TypeInfo
00282ce9: call   0x182f609b0
00282cee: lea    rcx, [rip + 0x3a7c50b]                   ; [0x3cff200] meta:System.Collections.IEnumerator_TypeInfo
00282cf5: call   0x182f609b0
00282cfa: lea    rcx, [rip + 0x3a8ba37]                   ; [0x3d0e738] meta:int_TypeInfo
00282d01: call   0x182f609b0
00282d06: lea    rcx, [rip + 0x3a35373]                   ; [0x3cb8080] metamethod:Method$System.Collections.Generic.List<string>.Add()
00282d0d: call   0x182f609b0
00282d12: lea    rcx, [rip + 0x3a338ff]                   ; [0x3cb6618] metamethod:Method$System.Collections.Generic.List<SongEntry>.get_Count()
00282d19: call   0x182f609b0
00282d1e: lea    rcx, [rip + 0x3a339ab]                   ; [0x3cb66d0] metamethod:Method$System.Collections.Generic.List<SongEntry>.get_Item()
00282d25: call   0x182f609b0
00282d2a: lea    rcx, [rip + 0x3a86927]                   ; [0x3d09658] metamethod:Method$System.MemoryExtensions.LastIndexOf<char>()
00282d31: call   0x182f609b0
00282d36: lea    rcx, [rip + 0x3a34413]                   ; [0x3cb7150] meta:System.IO.Path_TypeInfo
00282d3d: call   0x182f609b0
00282d42: lea    rcx, [rip + 0x3a1ebdf]                   ; [0x3ca1928] metamethod:Method$System.ReadOnlySpan<char>.Slice()
00282d49: call   0x182f609b0
00282d4e: lea    rcx, [rip + 0x3a1ec8b]                   ; [0x3ca19e0] metamethod:Method$System.ReadOnlySpan<char>.Slice()
00282d55: call   0x182f609b0
00282d5a: lea    rcx, [rip + 0x3a4f297]                   ; [0x3cd1ff8] meta:SongEntry_TypeInfo
00282d61: call   0x182f609b0
00282d66: lea    rcx, [rip + 0x3a155b3]                   ; [0x3c98320] meta:ʹʺʽˁʽˁˀʼʶʷʼ_TypeInfo
00282d6d: call   0x182f609b0
00282d72: lea    rcx, [rip + 0x3a15acf]                   ; [0x3c98848] meta:ʹʾʽʼʷʲʴʸʷʼˁ_TypeInfo
00282d79: call   0x182f609b0
00282d7e: lea    rcx, [rip + 0x3a167fb]                   ; [0x3c99580] meta:ʺˀʹʻˀʾʸʻʾʽʺ_TypeInfo
00282d85: call   0x182f609b0
00282d8a: lea    rcx, [rip + 0x3a1a307]                   ; [0x3c9d098] meta:ʾʲʽʻʺʶʺʺʷʿʺ_TypeInfo
00282d91: call   0x182f609b0
00282d96: lea    rcx, [rip + 0x3a1d633]                   ; [0x3ca03d0] meta:ˁʴʻʹʵʶʲʺʸˁʾ_TypeInfo
00282d9d: call   0x182f609b0
00282da2: lea    rcx, [rip + 0x3a6b7cf]                   ; [0x3cee578] str:'.chart'
00282da9: call   0x182f609b0
00282dae: lea    rcx, [rip + 0x3a6d5c3]                   ; [0x3cf0378] str:'.webm'
00282db5: call   0x182f609b0
00282dba: lea    rcx, [rip + 0x3a74e1f]                   ; [0x3cf7be0] str:'ogv'
00282dc1: call   0x182f609b0
00282dc6: lea    rcx, [rip + 0x3a608ab]                   ; [0x3ce3678] str:'mid'
00282dcd: call   0x182f609b0
00282dd2: lea    rcx, [rip + 0x3a4c33f]                   ; [0x3ccf118] str:'Cache log before: {0} songs, {1} paths'
00282dd9: call   0x182f609b0
00282dde: lea    rcx, [rip + 0x3a6c513]                   ; [0x3cef2f8] str:'.mid'
00282de5: call   0x182f609b0
00282dea: lea    rcx, [rip + 0x3a4009f]                   ; [0x3cc2e90] str:'srb'
00282df1: call   0x182f609b0
00282df6: lea    rcx, [rip + 0x3a72dc3]                   ; [0x3cf5bc0] str:'video'
00282dfd: call   0x182f609b0
00282e02: lea    rcx, [rip + 0x3a6d32f]                   ; [0x3cf0138] str:'.vp8'
00282e09: call   0x182f609b0
00282e0e: lea    rcx, [rip + 0x3a70a33]                   ; [0x3cf3848] str:'notes'
00282e15: call   0x182f609b0
00282e1a: lea    rcx, [rip + 0x3a6c1d7]                   ; [0x3ceeff8] str:'.ini'
00282e21: call   0x182f609b0
00282e26: lea    rcx, [rip + 0x3a35ed3]                   ; [0x3cb8d00] str:'song'
00282e2d: call   0x182f609b0
00282e32: lea    rcx, [rip + 0x3a33b27]                   ; [0x3cb6960] str:'sng'
00282e39: call   0x182f609b0
00282e3e: lea    rcx, [rip + 0x3a6c933]                   ; [0x3cef778] str:'.ogv'
00282e45: call   0x182f609b0
00282e4a: lea    rcx, [rip + 0x3a758cf]                   ; [0x3cf8720] str:'vp8'
00282e51: call   0x182f609b0
00282e56: lea    rcx, [rip + 0x3a3eb73]                   ; [0x3cc19d0] str:'chart'
00282e5d: call   0x182f609b0
00282e62: lea    rcx, [rip + 0x3a76187]                   ; [0x3cf8ff0] str:'webm'
00282e69: call   0x182f609b0
00282e6e: mov    byte ptr [rip + 0x3c8a8ca], 1            ; [0x3f0d73f] (bss)
00282e75: xorps  xmm0, xmm0
00282e78: xor    eax, eax
00282e7a: movups xmmword ptr [rsp + 0x108], xmm0
00282e82: mov    qword ptr [rsp + 0x118], rax
00282e8a: xor    r13d, r13d
00282e8d: mov    qword ptr [rsp + 0x58], r13
00282e92: mov    qword ptr [rsp + 0xa8], r13
00282e9a: mov    qword ptr [rsp + 0xa0], r13
00282ea2: mov    dword ptr [rsp + 0xd0], r13d
00282eaa: mov    dword ptr [r12 + 0x9c], 1
00282eb6: xor    edx, edx
00282eb8: mov    rcx, r12
00282ebb: call   0x18027cae0                              ; ʺˀʹʻˀʾʸʻʾʽʺ$$ʵʽʺʶˀʷʴʽʹʵʲ
00282ec0: mov    rax, qword ptr [rip + 0x3a1a1d1]         ; [0x3c9d098] meta:ʾʲʽʻʺʶʺʺʷʿʺ_TypeInfo
00282ec7: cmp    dword ptr [rax + 0xe0], r13d
00282ece: jne    0x180282edf
00282ed0: mov    rcx, rax
00282ed3: call   0x182f60cf0
00282ed8: mov    rax, qword ptr [rip + 0x3a1a1b9]         ; [0x3c9d098] meta:ʾʲʽʻʺʶʺʺʷʿʺ_TypeInfo
00282edf: mov    rax, qword ptr [rax + 0xb8]
00282ee6: mov    rax, qword ptr [rax]
00282ee9: test   rax, rax
00282eec: je     0x180284738
00282ef2: mov    eax, dword ptr [rax + 0x18]
00282ef5: mov    dword ptr [rsp + 0x380], eax
00282efc: lea    rdx, [rsp + 0x380]
00282f04: mov    rcx, qword ptr [rip + 0x3a8b82d]         ; [0x3d0e738] meta:int_TypeInfo
00282f0b: call   0x182f5fbe0
00282f10: mov    rbx, rax
00282f13: mov    rcx, qword ptr [r12 + 0x90]
00282f1b: test   rcx, rcx
00282f1e: je     0x180284738
00282f24: mov    ecx, dword ptr [rcx + 0x20]
00282f27: mov    dword ptr [rsp + 0x388], ecx
00282f2e: lea    rdx, [rsp + 0x388]
00282f36: mov    rcx, qword ptr [rip + 0x3a8b7fb]         ; [0x3d0e738] meta:int_TypeInfo
00282f3d: call   0x182f5fbe0
00282f42: xor    r9d, r9d
00282f45: mov    r8, rax
00282f48: mov    rdx, rbx
00282f4b: mov    rcx, qword ptr [rip + 0x3a4c1c6]         ; [0x3ccf118] str:'Cache log before: {0} songs, {1} paths'
00282f52: call   0x181982840                              ; System.String$$Format
00282f57: mov    rbx, rax
00282f5a: mov    rcx, qword ptr [rip + 0x3a553ef]         ; [0x3cd8350] meta:UnityEngine.Debug_TypeInfo
00282f61: cmp    dword ptr [rcx + 0xe0], r13d
00282f68: jne    0x180282f6f
00282f6a: call   0x182f60cf0
00282f6f: xor    edx, edx
00282f71: mov    rcx, rbx
00282f74: call   0x18285fd00                              ; UnityEngine.Debug$$Log
00282f79: mov    rcx, qword ptr [rip + 0x3a1a118]         ; [0x3c9d098] meta:ʾʲʽʻʺʶʺʺʷʿʺ_TypeInfo
00282f80: mov    rax, qword ptr [rcx + 0xb8]
00282f87: mov    rbx, qword ptr [rax]
00282f8a: test   rbx, rbx
00282f8d: je     0x180284738
00282f93: mov    ebx, dword ptr [rbx + 0x18]
00282f96: sub    ebx, 1
00282f99: js     0x180283086
00282f9f: nop    
00282fa0: cmp    dword ptr [rcx + 0xe0], r13d
00282fa7: jne    0x180282fb5
00282fa9: call   0x182f60cf0
00282fae: mov    rcx, qword ptr [rip + 0x3a1a0e3]         ; [0x3c9d098] meta:ʾʲʽʻʺʶʺʺʷʿʺ_TypeInfo
00282fb5: mov    rax, qword ptr [rcx + 0xb8]
00282fbc: mov    rcx, qword ptr [rax]
00282fbf: test   rcx, rcx
00282fc2: je     0x1802847b9
00282fc8: mov    r8, qword ptr [rip + 0x3a33701]          ; [0x3cb66d0] metamethod:Method$System.Collections.Generic.List<SongEntry>.get_Item()
00282fcf: mov    edx, ebx
00282fd1: call   0x180726570                              ; System.Collections.Generic.List<object>$$System.Collections.IList.get_Item
00282fd6: test   rax, rax
00282fd9: je     0x1802847b9
00282fdf: mov    rcx, qword ptr [r12 + 0x90]
00282fe7: test   rcx, rcx
00282fea: je     0x1802847b9
00282ff0: mov    rdi, qword ptr [rax + 0x30]
00282ff4: mov    r8, qword ptr [rip + 0x3a59dd5]          ; [0x3cdcdd0] metamethod:Method$System.Collections.Generic.HashSet<string>.Contains()
00282ffb: mov    rdx, rdi
00282ffe: call   0x181743c40                              ; System.Collections.Generic.HashSet<object>$$Contains
00283003: test   al, al
00283005: jne    0x180283055
00283007: mov    rax, qword ptr [rip + 0x3a1a08a]         ; [0x3c9d098] meta:ʾʲʽʻʺʶʺʺʷʿʺ_TypeInfo
0028300e: cmp    dword ptr [rax + 0xe0], r13d
00283015: jne    0x180283026
00283017: mov    rcx, rax
0028301a: call   0x182f60cf0
0028301f: mov    rax, qword ptr [rip + 0x3a1a072]         ; [0x3c9d098] meta:ʾʲʽʻʺʶʺʺʷʿʺ_TypeInfo
00283026: mov    rax, qword ptr [rax + 0xb8]
0028302d: mov    rcx, qword ptr [rax]
00283030: test   rcx, rcx
00283033: je     0x1802847b9
00283039: mov    edx, ebx
0028303b: dec    ebx
0028303d: mov    r8, qword ptr [rip + 0x3a3368c]          ; [0x3cb66d0] metamethod:Method$System.Collections.Generic.List<SongEntry>.get_Item()
00283044: call   0x180726570                              ; System.Collections.Generic.List<object>$$System.Collections.IList.get_Item
00283049: xor    edx, edx
0028304b: mov    rcx, rax
0028304e: call   0x1801726f0                              ; ʾʲʽʻʺʶʺʺʷʿʺ$$ʶʺʼʳʳʷʶˁʽʽʿ
00283053: jmp    0x180283075
00283055: mov    rcx, qword ptr [r12 + 0x90]
0028305d: test   rcx, rcx
00283060: je     0x1802847b9
00283066: mov    r8, qword ptr [rip + 0x3a59fa3]          ; [0x3cdd010] metamethod:Method$System.Collections.Generic.HashSet<string>.Remove()
0028306d: mov    rdx, rdi
00283070: call   0x18174a820                              ; System.Collections.Generic.HashSet<object>$$Remove
00283075: sub    ebx, 1
00283078: js     0x180283086
0028307a: mov    rcx, qword ptr [rip + 0x3a1a017]         ; [0x3c9d098] meta:ʾʲʽʻʺʶʺʺʷʿʺ_TypeInfo
00283081: jmp    0x180282fa0
00283086: mov    rcx, qword ptr [rip + 0x3a1d343]         ; [0x3ca03d0] meta:ˁʴʻʹʵʶʲʺʸˁʾ_TypeInfo
0028308d: cmp    dword ptr [rcx + 0xe0], r13d
00283094: jne    0x18028309b
00283096: call   0x182f60cf0
0028309b: xor    ecx, ecx
0028309d: call   0x180130720                              ; ˁʴʻʹʵʶʲʺʸˁʾ$$ʷʻʳʳʸʸʽˁʷˁʺ
002830a2: mov    dword ptr [r12 + 0x9c], 2
002830ae: mov    rdx, qword ptr [r12 + 0x90]
002830b6: test   rdx, rdx
002830b9: je     0x1802847b9
002830bf: mov    dword ptr [rsp + 0x50], r13d
002830c4: mov    r8, qword ptr [rip + 0x3a59e85]          ; [0x3cdcf50] metamethod:Method$System.Collections.Generic.HashSet<string>.GetEnumerator()
002830cb: lea    rcx, [rsp + 0x60]
002830d0: call   0x181746570                              ; System.Collections.Generic.HashSet<object>$$GetEnumerator
002830d5: movups xmm0, xmmword ptr [rsp + 0x60]
002830da: movups xmmword ptr [rsp + 0x108], xmm0
002830e2: movsd  xmm1, qword ptr [rsp + 0x70]
002830e8: movsd  qword ptr [rsp + 0x118], xmm1
002830f1: mov    qword ptr [rsp + 0xe0], r13
002830f9: lea    rax, [rsp + 0x108]
00283101: mov    qword ptr [rsp + 0xe8], rax
00283109: nop    dword ptr [rax]
00283110: mov    rdx, qword ptr [rip + 0x3a378b9]         ; [0x3cba9d0] metamethod:Method$System.Collections.Generic.HashSet.Enumerator<string>.MoveNext()
00283117: lea    rcx, [rsp + 0x108]
0028311f: call   0x1814f0f80                              ; System.Collections.Generic.HashSet.Enumerator<object>$$MoveNext
00283124: test   al, al
00283126: je     0x1802846a7
0028312c: mov    rax, qword ptr [r12 + 0xa8]
00283134: test   rax, rax
00283137: je     0x1802847a7
0028313d: cmp    byte ptr [rax + 0x20], 0
00283141: je     0x180284691
00283147: mov    rsi, qword ptr [rsp + 0x118]
0028314f: mov    qword ptr [rsp + 0xf0], rsi
00283157: mov    qword ptr [rsp + 0xd8], rsi
0028315f: inc    dword ptr [r12 + 0x98]
00283167: mov    qword ptr [rsp + 0x58], r13
0028316c: mov    qword ptr [rsp + 0x90], r13
00283174: lea    rax, [rsp + 0x58]
00283179: mov    qword ptr [rsp + 0x98], rax
00283181: movzx  eax, byte ptr [rip + 0x3c88fd3]          ; [0x3f0c15b] (bss)
00283188: test   al, al
0028318a: jne    0x1802831a0
0028318c: lea    rcx, [rip + 0x3a1e415]                   ; [0x3ca15a8] metamethod:Method$System.ReadOnlySpan<char>..ctor()
00283193: call   0x182f609b0
00283198: mov    al, 1
0028319a: mov    byte ptr [rip + 0x3c88fbb], al           ; [0x3f0c15b] (bss)
002831a0: xorps  xmm7, xmm7
002831a3: test   rsi, rsi
002831a6: je     0x1802831db
002831a8: xor    edx, edx
002831aa: mov    rcx, rsi
002831ad: call   0x1819829d0                              ; System.String$$GetRawStringData
002831b2: mov    dword ptr [rsp + 0x14c], r13d
002831ba: mov    qword ptr [rsp + 0x140], rax
002831c2: mov    eax, dword ptr [rsi + 0x10]
002831c5: mov    dword ptr [rsp + 0x148], eax
002831cc: movaps xmm7, xmmword ptr [rsp + 0x140]
002831d4: movzx  eax, byte ptr [rip + 0x3c88f80]          ; [0x3f0c15b] (bss)
002831db: mov    rbx, qword ptr [rip + 0x3a3fcae]         ; [0x3cc2e90] str:'srb'
002831e2: test   al, al
002831e4: jne    0x1802831f9
002831e6: lea    rcx, [rip + 0x3a1e3bb]                   ; [0x3ca15a8] metamethod:Method$System.ReadOnlySpan<char>..ctor()
002831ed: call   0x182f609b0
002831f2: mov    byte ptr [rip + 0x3c88f62], 1            ; [0x3f0c15b] (bss)
002831f9: xorps  xmm6, xmm6
002831fc: test   rbx, rbx
002831ff: je     0x18028322d
00283201: xor    edx, edx
00283203: mov    rcx, rbx
00283206: call   0x1819829d0                              ; System.String$$GetRawStringData
0028320b: mov    dword ptr [rsp + 0x15c], r13d
00283213: mov    qword ptr [rsp + 0x150], rax
0028321b: mov    eax, dword ptr [rbx + 0x10]
0028321e: mov    dword ptr [rsp + 0x158], eax
00283225: movaps xmm6, xmmword ptr [rsp + 0x150]
0028322d: mov    rcx, qword ptr [rip + 0x3a15614]         ; [0x3c98848] meta:ʹʾʽʼʷʲʴʸʷʼˁ_TypeInfo
00283234: cmp    dword ptr [rcx + 0xe0], 0
0028323b: jne    0x180283242
0028323d: call   0x182f60cf0
00283242: movdqa xmmword ptr [rsp + 0x40], xmm6
00283248: movdqa xmmword ptr [rsp + 0xb0], xmm7
00283251: xor    r8d, r8d
00283254: lea    rdx, [rsp + 0x40]
00283259: lea    rcx, [rsp + 0xb0]
00283261: call   0x1802569e0
00283266: test   al, al
00283268: jne    0x18028447a
0028326e: movzx  eax, byte ptr [rip + 0x3c88ee6]          ; [0x3f0c15b] (bss)
00283275: test   al, al
00283277: jne    0x18028328d
00283279: lea    rcx, [rip + 0x3a1e328]                   ; [0x3ca15a8] metamethod:Method$System.ReadOnlySpan<char>..ctor()
00283280: call   0x182f609b0
00283285: mov    al, 1
00283287: mov    byte ptr [rip + 0x3c88ece], al           ; [0x3f0c15b] (bss)
0028328d: xorps  xmm7, xmm7
00283290: test   rsi, rsi
00283293: je     0x1802832c8
00283295: xor    edx, edx
00283297: mov    rcx, rsi
0028329a: call   0x1819829d0                              ; System.String$$GetRawStringData
0028329f: mov    dword ptr [rsp + 0x16c], r13d
002832a7: mov    qword ptr [rsp + 0x160], rax
002832af: mov    eax, dword ptr [rsi + 0x10]
002832b2: mov    dword ptr [rsp + 0x168], eax
002832b9: movaps xmm7, xmmword ptr [rsp + 0x160]
002832c1: movzx  eax, byte ptr [rip + 0x3c88e93]          ; [0x3f0c15b] (bss)
002832c8: mov    rbx, qword ptr [rip + 0x3a33691]         ; [0x3cb6960] str:'sng'
002832cf: test   al, al
002832d1: jne    0x1802832e6
002832d3: lea    rcx, [rip + 0x3a1e2ce]                   ; [0x3ca15a8] metamethod:Method$System.ReadOnlySpan<char>..ctor()
002832da: call   0x182f609b0
002832df: mov    byte ptr [rip + 0x3c88e75], 1            ; [0x3f0c15b] (bss)
002832e6: xorps  xmm6, xmm6
002832e9: test   rbx, rbx
002832ec: je     0x18028331a
002832ee: xor    edx, edx
002832f0: mov    rcx, rbx
002832f3: call   0x1819829d0                              ; System.String$$GetRawStringData
002832f8: mov    dword ptr [rsp + 0x17c], r13d
00283300: mov    qword ptr [rsp + 0x170], rax
00283308: mov    eax, dword ptr [rbx + 0x10]
0028330b: mov    dword ptr [rsp + 0x178], eax
00283312: movaps xmm6, xmmword ptr [rsp + 0x170]
0028331a: mov    rcx, qword ptr [rip + 0x3a15527]         ; [0x3c98848] meta:ʹʾʽʼʷʲʴʸʷʼˁ_TypeInfo
00283321: cmp    dword ptr [rcx + 0xe0], 0
00283328: jne    0x18028332f
0028332a: call   0x182f60cf0
0028332f: movdqa xmmword ptr [rsp + 0x40], xmm6
00283335: movdqa xmmword ptr [rsp + 0xb0], xmm7
0028333e: xor    r8d, r8d
00283341: lea    rdx, [rsp + 0x40]
00283346: lea    rcx, [rsp + 0xb0]
0028334e: call   0x1802569e0
00283353: xor    r14b, r14b
00283356: mov    byte ptr [rsp + 0x388], r14b
0028335e: test   al, al
00283360: jne    0x180283d6b
00283366: mov    rax, qword ptr [rip + 0x3a33de3]         ; [0x3cb7150] meta:System.IO.Path_TypeInfo
0028336d: cmp    dword ptr [rax + 0xe0], 0
00283374: jne    0x180283385
00283376: mov    rcx, rax
00283379: call   0x182f60cf0
0028337e: mov    rax, qword ptr [rip + 0x3a33dcb]         ; [0x3cb7150] meta:System.IO.Path_TypeInfo
00283385: xor    cl, cl
00283387: mov    byte ptr [rsp + 0x380], cl
0028338e: mov    byte ptr [rsp + 0x30], cl
00283392: mov    r15, r13
00283395: mov    qword ptr [rsp + 0x80], r13
0028339d: mov    rax, qword ptr [rax + 0xb8]
002833a4: movzx  eax, word ptr [rax + 0xa]
002833a8: mov    word ptr [rsp + 0x88], ax
002833b0: xor    edx, edx
002833b2: mov    rcx, rsi
002833b5: call   0x181b121c0                              ; System.IO.Directory$$EnumerateFiles
002833ba: test   rax, rax
002833bd: je     0x180284754
002833c3: xor    ecx, ecx
002833c5: mov    r8, rax
002833c8: mov    rdx, qword ptr [rip + 0x3a4d221]         ; [0x3cd05f0] meta:System.Collections.Generic.IEnumerable<string>_TypeInfo
002833cf: call   0x182c44210
002833d4: mov    qword ptr [rsp + 0xa0], rax
002833dc: mov    qword ptr [rsp + 0xf8], r13
002833e4: lea    rsi, [rsp + 0xa0]
002833ec: mov    qword ptr [rsp + 0x100], rsi
002833f4: jmp    0x1802833fe
002833f6: mov    r15, qword ptr [rsp + 0x80]
002833fe: mov    r8, qword ptr [rsp + 0xa0]
00283406: test   r8, r8
00283409: je     0x180284749
0028340f: xor    ecx, ecx
00283411: mov    rdx, qword ptr [rip + 0x3a7bde8]         ; [0x3cff200] meta:System.Collections.IEnumerator_TypeInfo
00283418: call   0x182c44210
0028341d: test   al, al
0028341f: je     0x180283be7
00283425: mov    r8, qword ptr [rsp + 0xa0]
0028342d: test   r8, r8
00283430: je     0x180284744
00283436: xor    ecx, ecx
00283438: mov    rdx, qword ptr [rip + 0x3a53cd1]         ; [0x3cd7110] meta:System.Collections.Generic.IEnumerator<string>_TypeInfo
0028343f: call   0x182c44210
00283444: mov    r12, rax
00283447: cmp    byte ptr [rip + 0x3c88b7b], 0            ; [0x3f0bfc9] (bss)
0028344e: jne    0x180283463
00283450: lea    rcx, [rip + 0x3a1e151]                   ; [0x3ca15a8] metamethod:Method$System.ReadOnlySpan<char>..ctor()
00283457: call   0x182f609b0
0028345c: mov    byte ptr [rip + 0x3c88b66], 1            ; [0x3f0bfc9] (bss)
00283463: xorps  xmm1, xmm1
00283466: test   r12, r12
00283469: je     0x180283499
0028346b: xor    edx, edx
0028346d: mov    rcx, r12
00283470: call   0x1819829d0                              ; System.String$$GetRawStringData
00283475: mov    dword ptr [rsp + 0x18c], r13d
0028347d: mov    qword ptr [rsp + 0x180], rax
00283485: mov    eax, dword ptr [r12 + 0x10]
0028348a: mov    dword ptr [rsp + 0x188], eax
00283491: movaps xmm1, xmmword ptr [rsp + 0x180]
00283499: movq   rbx, xmm1
0028349e: movdqa xmm0, xmm1
002834a2: psrldq xmm0, 8
002834a7: movd   r15d, xmm0
002834ac: psrldq xmm1, 0xc
002834b1: movd   edi, xmm1
002834b5: mov    qword ptr [rsp + 0x190], rbx
002834bd: mov    dword ptr [rsp + 0x198], r15d
002834c5: mov    dword ptr [rsp + 0x19c], edi
002834cc: mov    edx, 0x2e
002834d1: mov    r8, qword ptr [rip + 0x3a86180]          ; [0x3d09658] metamethod:Method$System.MemoryExtensions.LastIndexOf<char>()
002834d8: lea    rcx, [rsp + 0x190]
002834e0: call   0x182c58100
002834e5: movsxd r14, eax
002834e8: cmp    r14d, -1
002834ec: je     0x1802833f6
002834f2: mov    qword ptr [rsp + 0x1a0], rbx
002834fa: mov    dword ptr [rsp + 0x1a8], r15d
00283502: mov    dword ptr [rsp + 0x1ac], edi
00283509: mov    r8, qword ptr [rip + 0x3a86148]          ; [0x3d09658] metamethod:Method$System.MemoryExtensions.LastIndexOf<char>()
00283510: movzx  edx, word ptr [rsp + 0x88]
00283518: lea    rcx, [rsp + 0x1a0]
00283520: call   0x182c58100
00283525: lea    edi, [rax + 1]
00283528: cmp    r14d, edi
0028352b: jle    0x1802833f6
00283531: mov    r13, qword ptr [rip + 0x3a1e3f0]         ; [0x3ca1928] metamethod:Method$System.ReadOnlySpan<char>.Slice()
00283538: cmp    r14d, r15d
0028353b: jbe    0x180283544
0028353d: xor    ecx, ecx
0028353f: call   0x181b75520                              ; System.ThrowHelper$$ThrowArgumentOutOfRangeException
00283544: xorps  xmm0, xmm0
00283547: movups xmmword ptr [rsp + 0xb0], xmm0
0028354f: mov    rcx, qword ptr [r13 + 0x20]
00283553: test   byte ptr [rcx + 0x135], 1
0028355a: jne    0x180283561
0028355c: call   0x182f65750
00283561: lea    rcx, [rbx + r14*2]
00283565: mov    qword ptr [rsp + 0xb0], rcx
0028356d: mov    eax, r15d
00283570: sub    eax, r14d
00283573: mov    dword ptr [rsp + 0xb8], eax
0028357a: mov    r13, qword ptr [rip + 0x3a1e45f]         ; [0x3ca19e0] metamethod:Method$System.ReadOnlySpan<char>.Slice()
00283581: sub    r14d, edi
00283584: cmp    edi, r15d
00283587: ja     0x180283591
00283589: sub    r15d, edi
0028358c: cmp    r14d, r15d
0028358f: jbe    0x180283598
00283591: xor    ecx, ecx
00283593: call   0x181b75520                              ; System.ThrowHelper$$ThrowArgumentOutOfRangeException
00283598: xorps  xmm0, xmm0
0028359b: movups xmmword ptr [rsp + 0x40], xmm0
002835a0: mov    rcx, qword ptr [r13 + 0x20]
002835a4: test   byte ptr [rcx + 0x135], 1
002835ab: jne    0x1802835b2
002835ad: call   0x182f65750
002835b2: movsxd rax, edi
002835b5: lea    rcx, [rbx + rax*2]
002835b9: mov    qword ptr [rsp + 0x40], rcx
002835be: mov    dword ptr [rsp + 0x48], r14d
002835c3: mov    rbx, qword ptr [rip + 0x3a7027e]         ; [0x3cf3848] str:'notes'
002835ca: cmp    byte ptr [rip + 0x3c88b8a], 0            ; [0x3f0c15b] (bss)
002835d1: jne    0x1802835e6
002835d3: lea    rcx, [rip + 0x3a1dfce]                   ; [0x3ca15a8] metamethod:Method$System.ReadOnlySpan<char>..ctor()
002835da: call   0x182f609b0
002835df: mov    byte ptr [rip + 0x3c88b75], 1            ; [0x3f0c15b] (bss)
002835e6: xorps  xmm6, xmm6
002835e9: test   rbx, rbx
002835ec: je     0x18028361f
002835ee: xor    edx, edx
002835f0: mov    rcx, rbx
002835f3: call   0x1819829d0                              ; System.String$$GetRawStringData
002835f8: xor    r13d, r13d
002835fb: mov    dword ptr [rsp + 0x1bc], r13d
00283603: mov    qword ptr [rsp + 0x1b0], rax
0028360b: mov    eax, dword ptr [rbx + 0x10]
0028360e: mov    dword ptr [rsp + 0x1b8], eax
00283615: movaps xmm6, xmmword ptr [rsp + 0x1b0]
0028361d: jmp    0x180283622
0028361f: xor    r13d, r13d
00283622: mov    rcx, qword ptr [rip + 0x3a1521f]         ; [0x3c98848] meta:ʹʾʽʼʷʲʴʸʷʼˁ_TypeInfo
00283629: cmp    dword ptr [rcx + 0xe0], 0
00283630: jne    0x180283637
00283632: call   0x182f60cf0
00283637: movaps xmm8, xmmword ptr [rsp + 0x40]
0028363d: movdqa xmmword ptr [rsp + 0x40], xmm6
00283643: movdqa xmmword ptr [rsp + 0x60], xmm8
0028364a: xor    r9d, r9d
0028364d: mov    r8b, 1
00283650: lea    rdx, [rsp + 0x40]
00283655: lea    rcx, [rsp + 0x60]
0028365a: call   0x1820fe510                              ; ʹʾʽʼʷʲʴʸʷʼˁ$$ʼʽʸʵʻʺʼʶʶʲʹ
0028365f: test   al, al
00283661: jne    0x180283a7e
00283667: mov    rbx, qword ptr [rip + 0x3a35692]         ; [0x3cb8d00] str:'song'
0028366e: cmp    byte ptr [rip + 0x3c88ae7], al           ; [0x3f0c15b] (bss)
00283674: jne    0x180283689
00283676: lea    rcx, [rip + 0x3a1df2b]                   ; [0x3ca15a8] metamethod:Method$System.ReadOnlySpan<char>..ctor()
0028367d: call   0x182f609b0
00283682: mov    byte ptr [rip + 0x3c88ad2], 1            ; [0x3f0c15b] (bss)
00283689: xorps  xmm6, xmm6
0028368c: test   rbx, rbx
0028368f: je     0x1802836bd
00283691: xor    edx, edx
00283693: mov    rcx, rbx
00283696: call   0x1819829d0                              ; System.String$$GetRawStringData
0028369b: mov    dword ptr [rsp + 0x1cc], r13d
002836a3: mov    qword ptr [rsp + 0x1c0], rax
002836ab: mov    eax, dword ptr [rbx + 0x10]
002836ae: mov    dword ptr [rsp + 0x1c8], eax
002836b5: movaps xmm6, xmmword ptr [rsp + 0x1c0]
002836bd: mov    rcx, qword ptr [rip + 0x3a15184]         ; [0x3c98848] meta:ʹʾʽʼʷʲʴʸʷʼˁ_TypeInfo
002836c4: cmp    dword ptr [rcx + 0xe0], 0
002836cb: jne    0x1802836d2
002836cd: call   0x182f60cf0
002836d2: movdqa xmmword ptr [rsp + 0x60], xmm6
002836d8: movdqa xmmword ptr [rsp + 0x40], xmm8
002836df: xor    r9d, r9d
002836e2: mov    r8b, 1
002836e5: lea    rdx, [rsp + 0x60]
002836ea: lea    rcx, [rsp + 0x40]
002836ef: call   0x1820fe510                              ; ʹʾʽʼʷʲʴʸʷʼˁ$$ʼʽʸʵʻʺʼʶʶʲʹ
002836f4: test   al, al
002836f6: je     0x1802837aa
002836fc: mov    rbx, qword ptr [rip + 0x3a6b8f5]         ; [0x3ceeff8] str:'.ini'
00283703: cmp    byte ptr [rip + 0x3c88a51], 0            ; [0x3f0c15b] (bss)
0028370a: jne    0x18028371f
0028370c: lea    rcx, [rip + 0x3a1de95]                   ; [0x3ca15a8] metamethod:Method$System.ReadOnlySpan<char>..ctor()
00283713: call   0x182f609b0
00283718: mov    byte ptr [rip + 0x3c88a3c], 1            ; [0x3f0c15b] (bss)
0028371f: xorps  xmm6, xmm6
00283722: test   rbx, rbx
00283725: je     0x180283753
00283727: xor    edx, edx
00283729: mov    rcx, rbx
0028372c: call   0x1819829d0                              ; System.String$$GetRawStringData
00283731: mov    dword ptr [rsp + 0x1dc], r13d
00283739: mov    qword ptr [rsp + 0x1d0], rax
00283741: mov    eax, dword ptr [rbx + 0x10]
00283744: mov    dword ptr [rsp + 0x1d8], eax
0028374b: movaps xmm6, xmmword ptr [rsp + 0x1d0]
00283753: mov    rcx, qword ptr [rip + 0x3a150ee]         ; [0x3c98848] meta:ʹʾʽʼʷʲʴʸʷʼˁ_TypeInfo
0028375a: cmp    dword ptr [rcx + 0xe0], 0
00283761: jne    0x180283768
00283763: call   0x182f60cf0
00283768: movaps xmm7, xmmword ptr [rsp + 0xb0]
00283770: movdqa xmmword ptr [rsp + 0x60], xmm6
00283776: movdqa xmmword ptr [rsp + 0x40], xmm7
0028377c: xor    r9d, r9d
0028377f: mov    r8b, 1
00283782: lea    rdx, [rsp + 0x60]
00283787: lea    rcx, [rsp + 0x40]
0028378c: call   0x1820fe510                              ; ʹʾʽʼʷʲʴʸʷʼˁ$$ʼʽʸʵʻʺʼʶʶʲʹ
00283791: test   al, al
00283793: je     0x1802837b2
00283795: mov    dil, 1
00283798: mov    byte ptr [rsp + 0x380], dil
002837a0: mov    byte ptr [rsp + 0x30], dil
002837a5: jmp    0x1802833f6
002837aa: movaps xmm7, xmmword ptr [rsp + 0xb0]
002837b2: mov    rbx, qword ptr [rip + 0x3a72407]         ; [0x3cf5bc0] str:'video'
002837b9: cmp    byte ptr [rip + 0x3c8899b], 0            ; [0x3f0c15b] (bss)
002837c0: jne    0x1802837d5
002837c2: lea    rcx, [rip + 0x3a1dddf]                   ; [0x3ca15a8] metamethod:Method$System.ReadOnlySpan<char>..ctor()
002837c9: call   0x182f609b0
002837ce: mov    byte ptr [rip + 0x3c88986], 1            ; [0x3f0c15b] (bss)
002837d5: xorps  xmm6, xmm6
002837d8: test   rbx, rbx
002837db: je     0x180283809
002837dd: xor    edx, edx
002837df: mov    rcx, rbx
002837e2: call   0x1819829d0                              ; System.String$$GetRawStringData
002837e7: mov    dword ptr [rsp + 0x1ec], r13d
002837ef: mov    qword ptr [rsp + 0x1e0], rax
002837f7: mov    eax, dword ptr [rbx + 0x10]
002837fa: mov    dword ptr [rsp + 0x1e8], eax
00283801: movaps xmm6, xmmword ptr [rsp + 0x1e0]
00283809: mov    rcx, qword ptr [rip + 0x3a15038]         ; [0x3c98848] meta:ʹʾʽʼʷʲʴʸʷʼˁ_TypeInfo
00283810: cmp    dword ptr [rcx + 0xe0], 0
00283817: jne    0x18028381e
00283819: call   0x182f60cf0
0028381e: movdqa xmmword ptr [rsp + 0x60], xmm6
00283824: movdqa xmmword ptr [rsp + 0x40], xmm8
0028382b: xor    r9d, r9d
0028382e: mov    r8b, 1
00283831: lea    rdx, [rsp + 0x60]
00283836: lea    rcx, [rsp + 0x40]
0028383b: call   0x1820fe510                              ; ʹʾʽʼʷʲʴʸʷʼˁ$$ʼʽʸʵʻʺʼʶʶʲʹ
00283840: test   al, al
00283842: mov    r15, qword ptr [rsp + 0x80]
0028384a: je     0x1802833fe
00283850: mov    r12, qword ptr [rsp + 0x370]
00283858: mov    rbx, qword ptr [r12 + 0xb8]
00283860: mov    rcx, qword ptr [rip + 0x3a14fe1]         ; [0x3c98848] meta:ʹʾʽʼʷʲʴʸʷʼˁ_TypeInfo
00283867: cmp    dword ptr [rcx + 0xe0], 0
0028386e: jne    0x180283875
00283870: call   0x182f60cf0
00283875: movdqa xmmword ptr [rsp + 0x60], xmm7
0028387b: xor    r9d, r9d
0028387e: mov    r8b, 1
00283881: lea    rdx, [rsp + 0x60]
00283886: mov    rcx, rbx
00283889: call   0x1820fd350                              ; ʹʾʽʼʷʲʴʸʷʼˁ$$ʸˁʿʺʳʸʵʹʼʺʷ
0028388e: test   al, al
00283890: je     0x1802833fe
00283896: mov    rbx, qword ptr [rip + 0x3a6cadb]         ; [0x3cf0378] str:'.webm'
0028389d: cmp    byte ptr [rip + 0x3c888b7], 0            ; [0x3f0c15b] (bss)
002838a4: jne    0x1802838b9
002838a6: lea    rcx, [rip + 0x3a1dcfb]                   ; [0x3ca15a8] metamethod:Method$System.ReadOnlySpan<char>..ctor()
002838ad: call   0x182f609b0
002838b2: mov    byte ptr [rip + 0x3c888a2], 1            ; [0x3f0c15b] (bss)
002838b9: xorps  xmm6, xmm6
002838bc: test   rbx, rbx
002838bf: je     0x1802838ed
002838c1: xor    edx, edx
002838c3: mov    rcx, rbx
002838c6: call   0x1819829d0                              ; System.String$$GetRawStringData
002838cb: mov    dword ptr [rsp + 0x1fc], r13d
002838d3: mov    qword ptr [rsp + 0x1f0], rax
002838db: mov    eax, dword ptr [rbx + 0x10]
002838de: mov    dword ptr [rsp + 0x1f8], eax
002838e5: movaps xmm6, xmmword ptr [rsp + 0x1f0]
002838ed: mov    rcx, qword ptr [rip + 0x3a14f54]         ; [0x3c98848] meta:ʹʾʽʼʷʲʴʸʷʼˁ_TypeInfo
002838f4: cmp    dword ptr [rcx + 0xe0], 0
002838fb: jne    0x180283902
002838fd: call   0x182f60cf0
00283902: movdqa xmmword ptr [rsp + 0x60], xmm6
00283908: movdqa xmmword ptr [rsp + 0x40], xmm7
0028390e: xor    r9d, r9d
00283911: mov    r8b, 1
00283914: lea    rdx, [rsp + 0x60]
00283919: lea    rcx, [rsp + 0x40]
0028391e: call   0x1820fe510                              ; ʹʾʽʼʷʲʴʸʷʼˁ$$ʼʽʸʵʻʺʼʶʶʲʹ
00283923: test   al, al
00283925: jne    0x180283a71
0028392b: mov    rbx, qword ptr [rip + 0x3a6c806]         ; [0x3cf0138] str:'.vp8'
00283932: cmp    byte ptr [rip + 0x3c88823], al           ; [0x3f0c15b] (bss)
00283938: jne    0x18028394d
0028393a: lea    rcx, [rip + 0x3a1dc67]                   ; [0x3ca15a8] metamethod:Method$System.ReadOnlySpan<char>..ctor()
00283941: call   0x182f609b0
00283946: mov    byte ptr [rip + 0x3c8880e], 1            ; [0x3f0c15b] (bss)
0028394d: xorps  xmm6, xmm6
00283950: test   rbx, rbx
00283953: je     0x180283981
00283955: xor    edx, edx
00283957: mov    rcx, rbx
0028395a: call   0x1819829d0                              ; System.String$$GetRawStringData
0028395f: mov    dword ptr [rsp + 0x20c], r13d
00283967: mov    qword ptr [rsp + 0x200], rax
0028396f: mov    eax, dword ptr [rbx + 0x10]
00283972: mov    dword ptr [rsp + 0x208], eax
00283979: movaps xmm6, xmmword ptr [rsp + 0x200]
00283981: mov    rcx, qword ptr [rip + 0x3a14ec0]         ; [0x3c98848] meta:ʹʾʽʼʷʲʴʸʷʼˁ_TypeInfo
00283988: cmp    dword ptr [rcx + 0xe0], 0
0028398f: jne    0x180283996
00283991: call   0x182f60cf0
00283996: movdqa xmmword ptr [rsp + 0x60], xmm6
0028399c: movdqa xmmword ptr [rsp + 0x40], xmm7
002839a2: xor    r9d, r9d
002839a5: mov    r8b, 1
002839a8: lea    rdx, [rsp + 0x60]
002839ad: lea    rcx, [rsp + 0x40]
002839b2: call   0x1820fe510                              ; ʹʾʽʼʷʲʴʸʷʼˁ$$ʼʽʸʵʻʺʼʶʶʲʹ
002839b7: test   al, al
002839b9: jne    0x180283a71
002839bf: mov    rbx, qword ptr [rip + 0x3a6bdb2]         ; [0x3cef778] str:'.ogv'
002839c6: cmp    byte ptr [rip + 0x3c8878f], al           ; [0x3f0c15b] (bss)
002839cc: jne    0x1802839e1
002839ce: lea    rcx, [rip + 0x3a1dbd3]                   ; [0x3ca15a8] metamethod:Method$System.ReadOnlySpan<char>..ctor()
002839d5: call   0x182f609b0
002839da: mov    byte ptr [rip + 0x3c8877a], 1            ; [0x3f0c15b] (bss)
002839e1: xorps  xmm6, xmm6
002839e4: test   rbx, rbx
002839e7: je     0x180283a15
002839e9: xor    edx, edx
002839eb: mov    rcx, rbx
002839ee: call   0x1819829d0                              ; System.String$$GetRawStringData
002839f3: mov    dword ptr [rsp + 0x21c], r13d
002839fb: mov    qword ptr [rsp + 0x210], rax
00283a03: mov    eax, dword ptr [rbx + 0x10]
00283a06: mov    dword ptr [rsp + 0x218], eax
00283a0d: movaps xmm6, xmmword ptr [rsp + 0x210]
00283a15: mov    rcx, qword ptr [rip + 0x3a14e2c]         ; [0x3c98848] meta:ʹʾʽʼʷʲʴʸʷʼˁ_TypeInfo
00283a1c: cmp    dword ptr [rcx + 0xe0], 0
00283a23: jne    0x180283a2a
00283a25: call   0x182f60cf0
00283a2a: movdqa xmmword ptr [rsp + 0x60], xmm6
00283a30: movdqa xmmword ptr [rsp + 0x40], xmm7
00283a36: xor    r9d, r9d
00283a39: mov    r8b, 1
00283a3c: lea    rdx, [rsp + 0x60]
00283a41: lea    rcx, [rsp + 0x40]
00283a46: call   0x1820fe510                              ; ʹʾʽʼʷʲʴʸʷʼˁ$$ʼʽʸʵʻʺʼʶʶʲʹ
00283a4b: test   al, al
00283a4d: jne    0x180283a71
00283a4f: mov    rcx, qword ptr [r12 + 0x28]
00283a54: test   rcx, rcx
00283a57: je     0x18028473e
00283a5d: mov    r8, qword ptr [rip + 0x3a3461c]          ; [0x3cb8080] metamethod:Method$System.Collections.Generic.List<string>.Add()
00283a64: mov    rdx, qword ptr [rsp + 0xf0]
00283a6c: call   0x182c425f0
00283a71: mov    byte ptr [rsp + 0x388], 1
00283a79: jmp    0x1802833fe
00283a7e: mov    rbx, qword ptr [rip + 0x3a6b873]         ; [0x3cef2f8] str:'.mid'
00283a85: cmp    byte ptr [rip + 0x3c886cf], 0            ; [0x3f0c15b] (bss)
00283a8c: jne    0x180283aa1
00283a8e: lea    rcx, [rip + 0x3a1db13]                   ; [0x3ca15a8] metamethod:Method$System.ReadOnlySpan<char>..ctor()
00283a95: call   0x182f609b0
00283a9a: mov    byte ptr [rip + 0x3c886ba], 1            ; [0x3f0c15b] (bss)
00283aa1: xorps  xmm6, xmm6
00283aa4: test   rbx, rbx
00283aa7: je     0x180283ad5
00283aa9: xor    edx, edx
00283aab: mov    rcx, rbx
00283aae: call   0x1819829d0                              ; System.String$$GetRawStringData
00283ab3: mov    dword ptr [rsp + 0x22c], r13d
00283abb: mov    qword ptr [rsp + 0x220], rax
00283ac3: mov    eax, dword ptr [rbx + 0x10]
00283ac6: mov    dword ptr [rsp + 0x228], eax
00283acd: movaps xmm6, xmmword ptr [rsp + 0x220]
00283ad5: mov    rcx, qword ptr [rip + 0x3a14d6c]         ; [0x3c98848] meta:ʹʾʽʼʷʲʴʸʷʼˁ_TypeInfo
00283adc: cmp    dword ptr [rcx + 0xe0], 0
00283ae3: jne    0x180283aea
00283ae5: call   0x182f60cf0
00283aea: movaps xmm7, xmmword ptr [rsp + 0xb0]
00283af2: movdqa xmmword ptr [rsp + 0x60], xmm6
00283af8: movdqa xmmword ptr [rsp + 0x40], xmm7
00283afe: xor    r9d, r9d
00283b01: mov    r8b, 1
00283b04: lea    rdx, [rsp + 0x60]
00283b09: lea    rcx, [rsp + 0x40]
00283b0e: call   0x1820fe510                              ; ʹʾʽʼʷʲʴʸʷʼˁ$$ʼʽʸʵʻʺʼʶʶʲʹ
00283b13: test   al, al
00283b15: jne    0x180283bcf
00283b1b: mov    rbx, qword ptr [rip + 0x3a6aa56]         ; [0x3cee578] str:'.chart'
00283b22: cmp    byte ptr [rip + 0x3c88633], al           ; [0x3f0c15b] (bss)
00283b28: jne    0x180283b3d
00283b2a: lea    rcx, [rip + 0x3a1da77]                   ; [0x3ca15a8] metamethod:Method$System.ReadOnlySpan<char>..ctor()
00283b31: call   0x182f609b0
00283b36: mov    byte ptr [rip + 0x3c8861e], 1            ; [0x3f0c15b] (bss)
00283b3d: xorps  xmm6, xmm6
00283b40: test   rbx, rbx
00283b43: je     0x180283b71
00283b45: xor    edx, edx
00283b47: mov    rcx, rbx
00283b4a: call   0x1819829d0                              ; System.String$$GetRawStringData
00283b4f: mov    dword ptr [rsp + 0x23c], r13d
00283b57: mov    qword ptr [rsp + 0x230], rax
00283b5f: mov    eax, dword ptr [rbx + 0x10]
00283b62: mov    dword ptr [rsp + 0x238], eax
00283b69: movaps xmm6, xmmword ptr [rsp + 0x230]
00283b71: mov    rcx, qword ptr [rip + 0x3a14cd0]         ; [0x3c98848] meta:ʹʾʽʼʷʲʴʸʷʼˁ_TypeInfo
00283b78: cmp    dword ptr [rcx + 0xe0], 0
00283b7f: jne    0x180283b86
00283b81: call   0x182f60cf0
00283b86: movdqa xmmword ptr [rsp + 0x60], xmm6
00283b8c: movdqa xmmword ptr [rsp + 0x40], xmm7
00283b92: xor    r9d, r9d
00283b95: mov    r8b, 1
00283b98: lea    rdx, [rsp + 0x60]
00283b9d: lea    rcx, [rsp + 0x40]
00283ba2: call   0x1820fe510                              ; ʹʾʽʼʷʲʴʸʷʼˁ$$ʼʽʸʵʻʺʼʶʶʲʹ
00283ba7: test   al, al
00283ba9: mov    r15, qword ptr [rsp + 0x80]
00283bb1: je     0x1802833fe
00283bb7: mov    dword ptr [rsp + 0x50], 1
00283bbf: mov    r15, r12
00283bc2: mov    qword ptr [rsp + 0x80], r12
00283bca: jmp    0x1802833fe
00283bcf: mov    dword ptr [rsp + 0x50], 2
00283bd7: mov    r15, r12
00283bda: mov    qword ptr [rsp + 0x80], r12
00283be2: jmp    0x1802833fe
00283be7: cmp    qword ptr [rsi], 0
00283beb: je     0x180283bfe
00283bed: xor    ecx, ecx
00283bef: mov    r8, qword ptr [rsi]
00283bf2: mov    rdx, qword ptr [rip + 0x3a7a0d7]         ; [0x3cfdcd0] meta:System.IDisposable_TypeInfo
00283bf9: call   0x182c42550
00283bfe: mov    rsi, qword ptr [rsp + 0xf0]
00283c06: movzx  edi, byte ptr [rsp + 0x380]
00283c0e: jmp    0x180283c58
00283c10: mov    r8, qword ptr [rsp + 0x100]
00283c18: cmp    qword ptr [r8], 0
00283c1c: je     0x180283c2f
00283c1e: xor    ecx, ecx
00283c20: mov    r8, qword ptr [r8]
00283c23: mov    rdx, qword ptr [rip + 0x3a7a0a6]         ; [0x3cfdcd0] meta:System.IDisposable_TypeInfo
00283c2a: call   0x182c42550
00283c2f: mov    rcx, qword ptr [rsp + 0xf8]
00283c37: test   rcx, rcx
00283c3a: jne    0x18028474f
00283c40: xor    r13d, r13d
00283c43: mov    rsi, qword ptr [rsp + 0xd8]
00283c4b: movzx  edi, byte ptr [rsp + 0x30]
00283c50: mov    r15, qword ptr [rsp + 0x80]
00283c58: movzx  r14d, byte ptr [rsp + 0x388]
00283c61: mov    r12, qword ptr [rsp + 0x370]
00283c69: jmp    0x1802842c3
00283c6e: mov    ebx, dword ptr [rsp + 0xd0]
00283c75: lea    eax, [rbx - 1]
00283c78: movsxd rcx, eax
00283c7b: mov    rdi, qword ptr [rsp + rcx*8 + 0xc0]
00283c83: test   rdi, rdi
00283c86: je     0x18028475f
00283c8c: mov    rax, qword ptr [rdi]
00283c8f: mov    rdx, qword ptr [rax + 0x190]
00283c96: mov    rcx, rdi
00283c99: call   qword ptr [rax + 0x188]
00283c9f: mov    r14, rax
00283ca2: lea    rcx, [rip + 0x3a5464f]                   ; [0x3cd82f8] str:"': "
00283ca9: call   0x182f609d0
00283cae: mov    rsi, rax
00283cb1: lea    rcx, [rip + 0x3a83b10]                   ; [0x3d077c8] str:"IOException while enumerating files in folder '"
00283cb8: call   0x182f609d0
00283cbd: xor    r13d, r13d
00283cc0: mov    qword ptr [rsp + 0x20], r13
00283cc5: mov    r9, r14
00283cc8: mov    r8, rsi
00283ccb: mov    rdx, qword ptr [rsp + 0xd8]
00283cd3: mov    rcx, rax
00283cd6: call   0x18197e8f0                              ; System.String$$Concat
00283cdb: mov    r15, rax
00283cde: mov    r12, qword ptr [rsp + 0x370]
00283ce6: mov    rsi, qword ptr [r12 + 0x20]
00283ceb: lea    rcx, [rip + 0x3a80cf6]                   ; [0x3d049e8] meta:ʺˀʹʻˀʾʸʻʾʽʺ.ʿˁʺʶʹʺʻʶʲʸʼ_TypeInfo
00283cf2: call   0x182f609d0
00283cf7: mov    rcx, rax
00283cfa: call   0x182f60c00
00283cff: mov    r14, rax
00283d02: xor    r9d, r9d
00283d05: mov    r8, rdi
00283d08: mov    rdx, r15
00283d0b: mov    rcx, rax
00283d0e: call   0x1802ba480                              ; ʺˀʹʻˀʾʸʻʾʽʺ.ʿˁʺʶʹʺʻʶʲʸʼ$$.ctor
00283d13: test   rsi, rsi
00283d16: je     0x18028475a
00283d1c: lea    rcx, [rip + 0x3a0fb1d]                   ; [0x3c93840] metamethod:Method$System.Collections.Generic.List<Exception>.Add()
00283d23: call   0x182f609d0
00283d28: mov    r8, rax
00283d2b: mov    rdx, r14
00283d2e: mov    rcx, rsi
00283d31: call   0x182c425f0
00283d36: lea    rcx, [rip + 0x3a54613]                   ; [0x3cd8350] meta:UnityEngine.Debug_TypeInfo
00283d3d: call   0x182f609d0
00283d42: cmp    dword ptr [rax + 0xe0], r13d
00283d49: jne    0x180283d53
00283d4b: mov    rcx, rax
00283d4e: call   0x182f60cf0
00283d53: xor    edx, edx
00283d55: mov    rcx, r15
00283d58: call   0x18285fb70                              ; UnityEngine.Debug$$LogWarning
00283d5d: dec    ebx
00283d5f: mov    dword ptr [rsp + 0xd0], ebx
00283d66: jmp    0x18028452c
00283d6b: mov    rcx, qword ptr [rip + 0x3a4e286]         ; [0x3cd1ff8] meta:SongEntry_TypeInfo
00283d72: call   0x182f60c00
00283d77: mov    rbx, rax
00283d7a: xor    r9d, r9d
00283d7d: mov    r8b, 1
00283d80: mov    rdx, rsi
00283d83: mov    rcx, rax
00283d86: call   0x18035fc60                              ; SongEntry$$.ctor
00283d8b: mov    qword ptr [rsp + 0x58], rbx
00283d90: test   rbx, rbx
00283d93: je     0x180284791
00283d99: xor    edx, edx
00283d9b: mov    rcx, rbx
00283d9e: call   0x180360a20                              ; SongEntry$$get_Sng
00283da3: mov    rbx, rax
00283da6: mov    r8, qword ptr [rip + 0x3a157d3]          ; [0x3c99580] meta:ʺˀʹʻˀʾʸʻʾʽʺ_TypeInfo
00283dad: cmp    dword ptr [r8 + 0xe0], 0
00283db5: jne    0x180283dc6
00283db7: mov    rcx, r8
00283dba: call   0x182f60cf0
00283dbf: mov    r8, qword ptr [rip + 0x3a157ba]          ; [0x3c99580] meta:ʺˀʹʻˀʾʸʻʾʽʺ_TypeInfo
00283dc6: test   rbx, rbx
00283dc9: je     0x18028478c
00283dcf: mov    r8, qword ptr [r8 + 0xb8]
00283dd6: xor    r9d, r9d
00283dd9: mov    r8, qword ptr [r8 + 0x10]
00283ddd: mov    rdx, qword ptr [rip + 0x3a6fa64]         ; [0x3cf3848] str:'notes'
00283de4: mov    rcx, rbx
00283de7: call   0x180264ea0                              ; ʵʻʾˁʸʶʿʸʸʽʾ$$ʻʵʾʴʽʻʲʶʳʲˀ
00283dec: mov    r15, rax
00283def: test   rax, rax
00283df2: je     0x180283fbc
00283df8: cmp    byte ptr [rip + 0x3c8835c], r14b         ; [0x3f0c15b] (bss)
00283dff: jne    0x180283e14
00283e01: lea    rcx, [rip + 0x3a1d7a0]                   ; [0x3ca15a8] metamethod:Method$System.ReadOnlySpan<char>..ctor()
00283e08: call   0x182f609b0
00283e0d: mov    byte ptr [rip + 0x3c88347], 1            ; [0x3f0c15b] (bss)
00283e14: xor    edx, edx
00283e16: mov    rcx, r15
00283e19: call   0x1819829d0                              ; System.String$$GetRawStringData
00283e1e: mov    dword ptr [rsp + 0x24c], r13d
00283e26: mov    qword ptr [rsp + 0x240], rax
00283e2e: mov    eax, dword ptr [r15 + 0x10]
00283e32: mov    dword ptr [rsp + 0x248], eax
00283e39: mov    rdi, qword ptr [rip + 0x3a5f838]         ; [0x3ce3678] str:'mid'
00283e40: cmp    byte ptr [rip + 0x3c88314], r14b         ; [0x3f0c15b] (bss)
00283e47: jne    0x180283e5c
00283e49: lea    rcx, [rip + 0x3a1d758]                   ; [0x3ca15a8] metamethod:Method$System.ReadOnlySpan<char>..ctor()
00283e50: call   0x182f609b0
00283e55: mov    byte ptr [rip + 0x3c882ff], 1            ; [0x3f0c15b] (bss)
00283e5c: xorps  xmm6, xmm6
00283e5f: test   rdi, rdi
00283e62: je     0x180283e90
00283e64: xor    edx, edx
00283e66: mov    rcx, rdi
00283e69: call   0x1819829d0                              ; System.String$$GetRawStringData
00283e6e: mov    dword ptr [rsp + 0x29c], r13d
00283e76: mov    qword ptr [rsp + 0x290], rax
00283e7e: mov    eax, dword ptr [rdi + 0x10]
00283e81: mov    dword ptr [rsp + 0x298], eax
00283e88: movaps xmm6, xmmword ptr [rsp + 0x290]
00283e90: mov    rcx, qword ptr [rip + 0x3a149b1]         ; [0x3c98848] meta:ʹʾʽʼʷʲʴʸʷʼˁ_TypeInfo
00283e97: cmp    dword ptr [rcx + 0xe0], 0
00283e9e: jne    0x180283ea5
00283ea0: call   0x182f60cf0
00283ea5: movaps xmm0, xmmword ptr [rsp + 0x240]
00283ead: movdqa xmmword ptr [rsp + 0x60], xmm6
00283eb3: movdqa xmmword ptr [rsp + 0x40], xmm0
00283eb9: xor    r8d, r8d
00283ebc: lea    rdx, [rsp + 0x60]
00283ec1: lea    rcx, [rsp + 0x40]
00283ec6: call   0x1802569e0
00283ecb: test   al, al
00283ecd: jne    0x180283fb4
00283ed3: cmp    byte ptr [rip + 0x3c88281], r14b         ; [0x3f0c15b] (bss)
00283eda: jne    0x180283eef
00283edc: lea    rcx, [rip + 0x3a1d6c5]                   ; [0x3ca15a8] metamethod:Method$System.ReadOnlySpan<char>..ctor()
00283ee3: call   0x182f609b0
00283ee8: mov    byte ptr [rip + 0x3c8826c], 1            ; [0x3f0c15b] (bss)
00283eef: xor    edx, edx
00283ef1: mov    rcx, r15
00283ef4: call   0x1819829d0                              ; System.String$$GetRawStringData
00283ef9: mov    dword ptr [rsp + 0x26c], r13d
00283f01: mov    qword ptr [rsp + 0x260], rax
00283f09: mov    eax, dword ptr [r15 + 0x10]
00283f0d: mov    dword ptr [rsp + 0x268], eax
00283f14: mov    rdi, qword ptr [rip + 0x3a3dab5]         ; [0x3cc19d0] str:'chart'
00283f1b: cmp    byte ptr [rip + 0x3c88239], r14b         ; [0x3f0c15b] (bss)
00283f22: jne    0x180283f37
00283f24: lea    rcx, [rip + 0x3a1d67d]                   ; [0x3ca15a8] metamethod:Method$System.ReadOnlySpan<char>..ctor()
00283f2b: call   0x182f609b0
00283f30: mov    byte ptr [rip + 0x3c88224], 1            ; [0x3f0c15b] (bss)
00283f37: xorps  xmm6, xmm6
00283f3a: test   rdi, rdi
00283f3d: je     0x180283f6b
00283f3f: xor    edx, edx
00283f41: mov    rcx, rdi
00283f44: call   0x1819829d0                              ; System.String$$GetRawStringData
00283f49: mov    dword ptr [rsp + 0x25c], r13d
00283f51: mov    qword ptr [rsp + 0x250], rax
00283f59: mov    eax, dword ptr [rdi + 0x10]
00283f5c: mov    dword ptr [rsp + 0x258], eax
00283f63: movaps xmm6, xmmword ptr [rsp + 0x250]
00283f6b: mov    rcx, qword ptr [rip + 0x3a148d6]         ; [0x3c98848] meta:ʹʾʽʼʷʲʴʸʷʼˁ_TypeInfo
00283f72: cmp    dword ptr [rcx + 0xe0], 0
00283f79: jne    0x180283f80
00283f7b: call   0x182f60cf0
00283f80: movaps xmm0, xmmword ptr [rsp + 0x260]
00283f88: movdqa xmmword ptr [rsp + 0x60], xmm6
00283f8e: movdqa xmmword ptr [rsp + 0x40], xmm0
00283f94: xor    r8d, r8d
00283f97: lea    rdx, [rsp + 0x60]
00283f9c: lea    rcx, [rsp + 0x40]
00283fa1: call   0x1802569e0
00283fa6: test   al, al
00283fa8: je     0x180283fbc
00283faa: mov    dword ptr [rsp + 0x50], 1
00283fb2: jmp    0x180283fbc
00283fb4: mov    dword ptr [rsp + 0x50], 2
00283fbc: mov    rax, qword ptr [rip + 0x3a6b8cd]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
00283fc3: cmp    dword ptr [rax + 0xe0], 0
00283fca: jne    0x180283fdb
00283fcc: mov    rcx, rax
00283fcf: call   0x182f60cf0
00283fd4: mov    rax, qword ptr [rip + 0x3a6b8b5]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
00283fdb: mov    rax, qword ptr [rax + 0xb8]
00283fe2: mov    r8, qword ptr [rax + 8]
00283fe6: test   r8, r8
00283fe9: je     0x180284782
00283fef: mov    dil, 1
00283ff2: xor    r9d, r9d
00283ff5: mov    r8, qword ptr [r8 + 0x130]
00283ffc: mov    rdx, qword ptr [rip + 0x3a71bbd]         ; [0x3cf5bc0] str:'video'
00284003: mov    rcx, rbx
00284006: call   0x180264ea0                              ; ʵʻʾˁʸʶʿʸʸʽʾ$$ʻʵʾʴʽʻʲʶʳʲˀ
0028400b: mov    rbx, rax
0028400e: test   rax, rax
00284011: je     0x1802842c3
00284017: cmp    byte ptr [rip + 0x3c8813d], r14b         ; [0x3f0c15b] (bss)
0028401e: jne    0x180284033
00284020: lea    rcx, [rip + 0x3a1d581]                   ; [0x3ca15a8] metamethod:Method$System.ReadOnlySpan<char>..ctor()
00284027: call   0x182f609b0
0028402c: mov    byte ptr [rip + 0x3c88128], dil          ; [0x3f0c15b] (bss)
00284033: xor    edx, edx
00284035: mov    rcx, rbx
00284038: call   0x1819829d0                              ; System.String$$GetRawStringData
0028403d: mov    dword ptr [rsp + 0x28c], r13d
00284045: mov    qword ptr [rsp + 0x280], rax
0028404d: mov    eax, dword ptr [rbx + 0x10]
00284050: mov    dword ptr [rsp + 0x288], eax
00284057: mov    rdi, qword ptr [rip + 0x3a74f92]         ; [0x3cf8ff0] str:'webm'
0028405e: cmp    byte ptr [rip + 0x3c880f6], r14b         ; [0x3f0c15b] (bss)
00284065: jne    0x18028407a
00284067: lea    rcx, [rip + 0x3a1d53a]                   ; [0x3ca15a8] metamethod:Method$System.ReadOnlySpan<char>..ctor()
0028406e: call   0x182f609b0
00284073: mov    byte ptr [rip + 0x3c880e1], 1            ; [0x3f0c15b] (bss)
0028407a: xorps  xmm6, xmm6
0028407d: test   rdi, rdi
00284080: je     0x1802840ae
00284082: xor    edx, edx
00284084: mov    rcx, rdi
00284087: call   0x1819829d0                              ; System.String$$GetRawStringData
0028408c: mov    dword ptr [rsp + 0x27c], r13d
00284094: mov    qword ptr [rsp + 0x270], rax
0028409c: mov    eax, dword ptr [rdi + 0x10]
0028409f: mov    dword ptr [rsp + 0x278], eax
002840a6: movaps xmm6, xmmword ptr [rsp + 0x270]
002840ae: mov    rcx, qword ptr [rip + 0x3a14793]         ; [0x3c98848] meta:ʹʾʽʼʷʲʴʸʷʼˁ_TypeInfo
002840b5: cmp    dword ptr [rcx + 0xe0], 0
002840bc: jne    0x1802840c3
002840be: call   0x182f60cf0
002840c3: mov    r14b, 1
002840c6: movaps xmm0, xmmword ptr [rsp + 0x280]
002840ce: movdqa xmmword ptr [rsp + 0x60], xmm6
002840d4: movdqa xmmword ptr [rsp + 0x40], xmm0
002840da: xor    r8d, r8d
002840dd: lea    rdx, [rsp + 0x60]
002840e2: lea    rcx, [rsp + 0x40]
002840e7: call   0x1802569e0
002840ec: test   al, al
002840ee: jne    0x1802842bf
002840f4: cmp    byte ptr [rip + 0x3c88061], al           ; [0x3f0c15b] (bss)
002840fa: jne    0x18028410f
002840fc: lea    rcx, [rip + 0x3a1d4a5]                   ; [0x3ca15a8] metamethod:Method$System.ReadOnlySpan<char>..ctor()
00284103: call   0x182f609b0
00284108: mov    byte ptr [rip + 0x3c8804c], r14b         ; [0x3f0c15b] (bss)
0028410f: xor    edx, edx
00284111: mov    rcx, rbx
00284114: call   0x1819829d0                              ; System.String$$GetRawStringData
00284119: mov    dword ptr [rsp + 0x2ac], r13d
00284121: mov    qword ptr [rsp + 0x2a0], rax
00284129: mov    eax, dword ptr [rbx + 0x10]
0028412c: mov    dword ptr [rsp + 0x2a8], eax
00284133: mov    rdi, qword ptr [rip + 0x3a745e6]         ; [0x3cf8720] str:'vp8'
0028413a: cmp    byte ptr [rip + 0x3c8801a], 0            ; [0x3f0c15b] (bss)
00284141: jne    0x180284156
00284143: lea    rcx, [rip + 0x3a1d45e]                   ; [0x3ca15a8] metamethod:Method$System.ReadOnlySpan<char>..ctor()
0028414a: call   0x182f609b0
0028414f: mov    byte ptr [rip + 0x3c88005], r14b         ; [0x3f0c15b] (bss)
00284156: xorps  xmm6, xmm6
00284159: test   rdi, rdi
0028415c: je     0x18028418a
0028415e: xor    edx, edx
00284160: mov    rcx, rdi
00284163: call   0x1819829d0                              ; System.String$$GetRawStringData
00284168: mov    dword ptr [rsp + 0x13c], r13d
00284170: mov    qword ptr [rsp + 0x130], rax
00284178: mov    eax, dword ptr [rdi + 0x10]
0028417b: mov    dword ptr [rsp + 0x138], eax
00284182: movaps xmm6, xmmword ptr [rsp + 0x130]
0028418a: mov    rcx, qword ptr [rip + 0x3a146b7]         ; [0x3c98848] meta:ʹʾʽʼʷʲʴʸʷʼˁ_TypeInfo
00284191: cmp    dword ptr [rcx + 0xe0], 0
00284198: jne    0x18028419f
0028419a: call   0x182f60cf0
0028419f: movaps xmm0, xmmword ptr [rsp + 0x2a0]
002841a7: movdqa xmmword ptr [rsp + 0x60], xmm6
002841ad: movdqa xmmword ptr [rsp + 0x40], xmm0
002841b3: xor    r8d, r8d
002841b6: lea    rdx, [rsp + 0x60]
002841bb: lea    rcx, [rsp + 0x40]
002841c0: call   0x1802569e0
002841c5: test   al, al
002841c7: jne    0x1802842bf
002841cd: cmp    byte ptr [rip + 0x3c87f88], al           ; [0x3f0c15b] (bss)
002841d3: jne    0x1802841e8
002841d5: lea    rcx, [rip + 0x3a1d3cc]                   ; [0x3ca15a8] metamethod:Method$System.ReadOnlySpan<char>..ctor()
002841dc: call   0x182f609b0
002841e1: mov    byte ptr [rip + 0x3c87f73], r14b         ; [0x3f0c15b] (bss)
002841e8: xor    edx, edx
002841ea: mov    rcx, rbx
002841ed: call   0x1819829d0                              ; System.String$$GetRawStringData
002841f2: mov    dword ptr [rsp + 0x2cc], r13d
002841fa: mov    qword ptr [rsp + 0x2c0], rax
00284202: mov    eax, dword ptr [rbx + 0x10]
00284205: mov    dword ptr [rsp + 0x2c8], eax
0028420c: mov    rbx, qword ptr [rip + 0x3a739cd]         ; [0x3cf7be0] str:'ogv'
00284213: cmp    byte ptr [rip + 0x3c87f41], 0            ; [0x3f0c15b] (bss)
0028421a: jne    0x18028422f
0028421c: lea    rcx, [rip + 0x3a1d385]                   ; [0x3ca15a8] metamethod:Method$System.ReadOnlySpan<char>..ctor()
00284223: call   0x182f609b0
00284228: mov    byte ptr [rip + 0x3c87f2c], r14b         ; [0x3f0c15b] (bss)
0028422f: xorps  xmm6, xmm6
00284232: test   rbx, rbx
00284235: je     0x180284263
00284237: xor    edx, edx
00284239: mov    rcx, rbx
0028423c: call   0x1819829d0                              ; System.String$$GetRawStringData
00284241: mov    dword ptr [rsp + 0x2bc], r13d
00284249: mov    qword ptr [rsp + 0x2b0], rax
00284251: mov    eax, dword ptr [rbx + 0x10]
00284254: mov    dword ptr [rsp + 0x2b8], eax
0028425b: movaps xmm6, xmmword ptr [rsp + 0x2b0]
00284263: mov    rcx, qword ptr [rip + 0x3a145de]         ; [0x3c98848] meta:ʹʾʽʼʷʲʴʸʷʼˁ_TypeInfo
0028426a: cmp    dword ptr [rcx + 0xe0], 0
00284271: jne    0x180284278
00284273: call   0x182f60cf0
00284278: movaps xmm0, xmmword ptr [rsp + 0x2c0]
00284280: movdqa xmmword ptr [rsp + 0x60], xmm6
00284286: movdqa xmmword ptr [rsp + 0x40], xmm0
0028428c: xor    r8d, r8d
0028428f: lea    rdx, [rsp + 0x60]
00284294: lea    rcx, [rsp + 0x40]
00284299: call   0x1802569e0
0028429e: test   al, al
002842a0: jne    0x1802842bf
002842a2: mov    rcx, qword ptr [r12 + 0x28]
002842a7: test   rcx, rcx
002842aa: je     0x180284769
002842b0: mov    r8, qword ptr [rip + 0x3a33dc9]          ; [0x3cb8080] metamethod:Method$System.Collections.Generic.List<string>.Add()
002842b7: mov    rdx, rsi
002842ba: call   0x182c425f0
002842bf: movzx  edi, r14b
002842c3: test   r15, r15
002842c6: je     0x180284453
002842cc: cmp    dword ptr [rsp + 0x50], 0
002842d1: je     0x180284453
002842d7: mov    rbx, qword ptr [rsp + 0x58]
002842dc: test   rbx, rbx
002842df: jne    0x18028430f
002842e1: mov    rcx, qword ptr [rip + 0x3a4dd10]         ; [0x3cd1ff8] meta:SongEntry_TypeInfo
002842e8: call   0x182f60c00
002842ed: mov    rbx, rax
002842f0: xor    r9d, r9d
002842f3: mov    r8b, 1
002842f6: mov    rdx, rsi
002842f9: mov    rcx, rax
002842fc: call   0x18035fc60                              ; SongEntry$$.ctor
00284301: mov    qword ptr [rsp + 0x58], rbx
00284306: test   rbx, rbx
00284309: je     0x18028477d
0028430f: mov    byte ptr [rbx + 0x70], r14b
00284313: mov    rcx, qword ptr [rsp + 0x58]
00284318: test   rcx, rcx
0028431b: je     0x180284778
00284321: mov    qword ptr [rcx + 0x78], r15
00284325: add    rcx, 0x78
00284329: mov    rdx, r15
0028432c: call   0x182f5fc00
00284331: mov    rbx, qword ptr [rsp + 0x58]
00284336: mov    rcx, qword ptr [rip + 0x3a531d3]         ; [0x3cd7510] meta:System.DateTime_TypeInfo
0028433d: cmp    dword ptr [rcx + 0xe0], 0
00284344: jne    0x18028434b
00284346: call   0x182f60cf0
0028434b: xor    ecx, ecx
0028434d: call   0x181b46c70                              ; System.DateTime$$get_Now
00284352: mov    qword ptr [rsp + 0xa8], rax
0028435a: xor    edx, edx
0028435c: lea    rcx, [rsp + 0xa8]
00284364: call   0x181b46860                              ; System.DateTime$$get_Date
00284369: test   rbx, rbx
0028436c: je     0x180284773
00284372: mov    qword ptr [rbx + 0x68], rax
00284376: xor    r8d, r8d
00284379: mov    rdx, qword ptr [rsp + 0x58]
0028437e: mov    rcx, r12
00284381: call   0x18028ab20                              ; ʺˀʹʻˀʾʸʻʾʽʺ$$ʿʼʴʷʷˀʹʻʻʺʲ
00284386: test   al, al
00284388: je     0x18028444e
0028438e: xor    r8d, r8d
00284391: mov    rdx, qword ptr [rsp + 0x58]
00284396: mov    rcx, r12
00284399: call   0x18027e730                              ; ʺˀʹʻˀʾʸʻʾʽʺ$$ʵʿʺʿʴʵʻˀʻʵʳ
0028439e: test   al, al
002843a0: je     0x18028442c
002843a6: mov    rax, qword ptr [rip + 0x3a13f73]         ; [0x3c98320] meta:ʹʺʽˁʽˁˀʼʶʷʼ_TypeInfo
002843ad: mov    rcx, qword ptr [rax + 0xb8]
002843b4: xor    edx, edx
002843b6: mov    rcx, qword ptr [rcx + 0x1e0]
002843bd: call   0x18210bf30                              ; ʽʾʺʼʶʺʻʹʹʵʵ$$ʴˁʺʸʲʶʸʵʹʹʿ
002843c2: test   al, al
002843c4: jne    0x180284403
002843c6: mov    rax, qword ptr [rsp + 0x58]
002843cb: test   rax, rax
002843ce: je     0x18028476e
002843d4: movups xmm6, xmmword ptr [rax + 0x38]
002843d8: mov    rcx, qword ptr [rip + 0x3a18cb9]         ; [0x3c9d098] meta:ʾʲʽʻʺʶʺʺʷʿʺ_TypeInfo
002843df: cmp    dword ptr [rcx + 0xe0], 0
002843e6: jne    0x1802843ed
002843e8: call   0x182f60cf0
002843ed: movdqa xmmword ptr [rsp + 0x60], xmm6
002843f3: xor    edx, edx
002843f5: lea    rcx, [rsp + 0x60]
002843fa: call   0x180177fd0                              ; ʾʲʽʻʺʶʺʺʷʿʺ$$ʿʿˁʲʾʶˀʹʳʴʺ
002843ff: test   al, al
00284401: jne    0x180284427
00284403: mov    rbx, qword ptr [rsp + 0x58]
00284408: mov    rcx, qword ptr [rip + 0x3a18c89]         ; [0x3c9d098] meta:ʾʲʽʻʺʶʺʺʷʿʺ_TypeInfo
0028440f: cmp    dword ptr [rcx + 0xe0], 0
00284416: jne    0x18028441d
00284418: call   0x182f60cf0
0028441d: xor    edx, edx
0028441f: mov    rcx, rbx
00284422: call   0x180171d30                              ; ʾʲʽʻʺʶʺʺʷʿʺ$$ʴʿʹʳʵʵʹʴʴʵʻ
00284427: jmp    0x18028452c
0028442c: mov    rcx, qword ptr [r12 + 0x48]
00284431: test   rcx, rcx
00284434: je     0x180284764
0028443a: mov    r8, qword ptr [rip + 0x3a33c3f]          ; [0x3cb8080] metamethod:Method$System.Collections.Generic.List<string>.Add()
00284441: mov    rdx, rsi
00284444: call   0x182c425f0
00284449: jmp    0x18028452c
0028444e: jmp    0x18028452c
00284453: test   dil, dil
00284456: je     0x180284475
00284458: mov    rcx, qword ptr [r12 + 0x50]
0028445d: test   rcx, rcx
00284460: je     0x180284787
00284466: mov    r8, qword ptr [rip + 0x3a33c13]          ; [0x3cb8080] metamethod:Method$System.Collections.Generic.List<string>.Add()
0028446d: mov    rdx, rsi
00284470: call   0x182c425f0
00284475: jmp    0x18028452c
0028447a: mov    rcx, qword ptr [rip + 0x3a4db77]         ; [0x3cd1ff8] meta:SongEntry_TypeInfo
00284481: call   0x182f60c00
00284486: mov    rbx, rax
00284489: xor    r9d, r9d
0028448c: mov    r8b, 1
0028448f: mov    rdx, rsi
00284492: mov    rcx, rax
00284495: call   0x18035fc60                              ; SongEntry$$.ctor
0028449a: test   rbx, rbx
0028449d: je     0x180284796
002844a3: xor    edx, edx
002844a5: mov    rcx, rbx
002844a8: call   0x18035b5d0                              ; SongEntry$$ʾʳʺˁʻʾʲʾʻʼʲ
002844ad: test   al, al
002844af: je     0x18028452c
002844b1: xor    edx, edx
002844b3: mov    rcx, rbx
002844b6: call   0x18035ace0                              ; SongEntry$$ʹʼˁʼʸʵʽʾʵʴʽ
002844bb: xor    r8d, r8d
002844be: mov    rdx, rbx
002844c1: mov    rcx, r12
002844c4: call   0x18027e730                              ; ʺˀʹʻˀʾʸʻʾʽʺ$$ʵʿʺʿʴʵʻˀʻʵʳ
002844c9: test   al, al
002844cb: je     0x18028452c
002844cd: mov    byte ptr [rbx + 0x70], 0
002844d1: xor    edx, edx
002844d3: mov    rcx, qword ptr [rbx + 0x30]
002844d7: call   0x181b1acf0                              ; System.IO.File$$GetLastWriteTime
002844dc: mov    qword ptr [rsp + 0xa8], rax
002844e4: mov    rcx, qword ptr [rip + 0x3a53025]         ; [0x3cd7510] meta:System.DateTime_TypeInfo
002844eb: cmp    dword ptr [rcx + 0xe0], 0
002844f2: jne    0x1802844f9
002844f4: call   0x182f60cf0
002844f9: xor    edx, edx
002844fb: lea    rcx, [rsp + 0xa8]
00284503: call   0x181b46860                              ; System.DateTime$$get_Date
00284508: mov    qword ptr [rbx + 0x68], rax
0028450c: mov    rcx, qword ptr [rip + 0x3a18b85]         ; [0x3c9d098] meta:ʾʲʽʻʺʶʺʺʷʿʺ_TypeInfo
00284513: cmp    dword ptr [rcx + 0xe0], 0
0028451a: jne    0x180284521
0028451c: call   0x182f60cf0
00284521: xor    edx, edx
00284523: mov    rcx, rbx
00284526: call   0x180171d30                              ; ʾʲʽʻʺʶʺʺʷʿʺ$$ʴʿʹʳʵʵʹʴʴʵʻ
0028452b: nop    
0028452c: lea    rcx, [rsp + 0x98]
00284534: call   0x18026da10
00284539: jmp    0x180283110
0028453e: mov    r12, qword ptr [rsp + 0x370]
00284546: cmp    qword ptr [r12 + 0x90], 0
0028454f: je     0x18028458d
00284551: mov    rbx, qword ptr [r12 + 0x90]
00284559: mov    edi, dword ptr [r12 + 0x98]
00284561: lea    rcx, [rip + 0x3a58b68]                   ; [0x3cdd0d0] metamethod:Method$System.Collections.Generic.HashSet<string>.get_Count()
00284568: call   0x182f609d0
0028456d: cmp    edi, dword ptr [rbx + 0x20]
00284570: jg     0x18028457c
00284572: mov    rdi, qword ptr [rsp + 0xd8]
0028457a: jmp    0x18028459c
0028457c: lea    rcx, [rip + 0x3a82e1d]                   ; [0x3d073a0] str:'<OOB PATH>'
00284583: call   0x182f609d0
00284588: mov    rdi, rax
0028458b: jmp    0x18028459c
0028458d: lea    rcx, [rip + 0x3a82c94]                   ; [0x3d07228] str:'<NULL PATH>'
00284594: call   0x182f609d0
00284599: mov    rdi, rax
0028459c: mov    ebx, dword ptr [rsp + 0xd0]
002845a3: lea    eax, [rbx - 1]
002845a6: movsxd rcx, eax
002845a9: mov    r14, qword ptr [rsp + rcx*8 + 0xc0]
002845b1: lea    rcx, [rip + 0x3a266c0]                   ; [0x3caac78] str:'Encountered exception while attempting to load {0}'
002845b8: call   0x182f609d0
002845bd: xor    r8d, r8d
002845c0: mov    rdx, rdi
002845c3: mov    rcx, rax
002845c6: call   0x181982590                              ; System.String$$Format
002845cb: mov    r15, rax
002845ce: mov    rdi, qword ptr [r12 + 0x20]
002845d3: lea    rcx, [rip + 0x3a8040e]                   ; [0x3d049e8] meta:ʺˀʹʻˀʾʸʻʾʽʺ.ʿˁʺʶʹʺʻʶʲʸʼ_TypeInfo
002845da: call   0x182f609d0
002845df: mov    rcx, rax
002845e2: call   0x182f60c00
002845e7: mov    rsi, rax
002845ea: xor    r9d, r9d
002845ed: mov    r8, r14
002845f0: mov    rdx, r15
002845f3: mov    rcx, rax
002845f6: call   0x1802ba480                              ; ʺˀʹʻˀʾʸʻʾʽʺ.ʿˁʺʶʹʺʻʶʲʸʼ$$.ctor
002845fb: test   rdi, rdi
002845fe: je     0x18028479c
00284604: lea    rcx, [rip + 0x3a0f235]                   ; [0x3c93840] metamethod:Method$System.Collections.Generic.List<Exception>.Add()
0028460b: call   0x182f609d0
00284610: mov    r8, rax
00284613: mov    rdx, rsi
00284616: mov    rcx, rdi
00284619: call   0x182c425f0
0028461e: lea    rcx, [rip + 0x3a53d2b]                   ; [0x3cd8350] meta:UnityEngine.Debug_TypeInfo
00284625: call   0x182f609d0
0028462a: cmp    dword ptr [rax + 0xe0], 0
00284631: jne    0x18028463b
00284633: mov    rcx, rax
00284636: call   0x182f60cf0
0028463b: xor    edx, edx
0028463d: mov    rcx, r14
00284640: call   0x18285f4c0                              ; UnityEngine.Debug$$LogException
00284645: dec    ebx
00284647: mov    dword ptr [rsp + 0xd0], ebx
0028464e: lea    rcx, [rsp + 0x98]
00284656: call   0x18026da10
0028465b: xor    r13d, r13d
0028465e: jmp    0x180283110
00284663: lea    rcx, [rsp + 0x98]
0028466b: call   0x18026da10
00284670: mov    rcx, qword ptr [rsp + 0x90]
00284678: test   rcx, rcx
0028467b: jne    0x1802847a2
00284681: xor    r13d, r13d
00284684: mov    r12, qword ptr [rsp + 0x370]
0028468c: jmp    0x180283110
00284691: mov    rdx, qword ptr [rip + 0x3a36280]         ; [0x3cba918] metamethod:Method$System.Collections.Generic.HashSet.Enumerator<string>.Dispose()
00284698: mov    rcx, qword ptr [rsp + 0xe8]
002846a0: call   0x180006d60                              ; System.Configuration.ConfigurationCollectionAttribute$$.ctor
002846a5: jmp    0x1802846ed
002846a7: mov    rdx, qword ptr [rip + 0x3a3626a]         ; [0x3cba918] metamethod:Method$System.Collections.Generic.HashSet.Enumerator<string>.Dispose()
002846ae: mov    rcx, qword ptr [rsp + 0xe8]
002846b6: call   0x180006d60                              ; System.Configuration.ConfigurationCollectionAttribute$$.ctor
002846bb: jmp    0x1802846ed
002846bd: mov    rdx, qword ptr [rip + 0x3a36254]         ; [0x3cba918] metamethod:Method$System.Collections.Generic.HashSet.Enumerator<string>.Dispose()
002846c4: mov    rcx, qword ptr [rsp + 0xe8]
002846cc: call   0x180006d60                              ; System.Configuration.ConfigurationCollectionAttribute$$.ctor
002846d1: mov    rcx, qword ptr [rsp + 0xe0]
002846d9: test   rcx, rcx
002846dc: jne    0x1802847ad
002846e2: xor    r13d, r13d
002846e5: mov    r12, qword ptr [rsp + 0x370]
002846ed: mov    rcx, qword ptr [r12 + 0x90]
002846f5: test   rcx, rcx
002846f8: je     0x1802847b3
002846fe: mov    rdx, qword ptr [rip + 0x3a5860b]         ; [0x3cdcd10] metamethod:Method$System.Collections.Generic.HashSet<string>.Clear()
00284705: call   0x181743720                              ; System.Collections.Generic.HashSet<ˁʶʾʿʲʵʷʲʼʵʻ>$$Clear
0028470a: mov    dword ptr [r12 + 0x98], r13d
00284712: lea    r11, [rsp + 0x330]
0028471a: movaps xmm6, xmmword ptr [r11 - 0x10]
0028471f: movaps xmm7, xmmword ptr [r11 - 0x20]
00284724: movaps xmm8, xmmword ptr [r11 - 0x30]
00284729: mov    rsp, r11
0028472c: pop    r15
0028472e: pop    r14
00284730: pop    r13
00284732: pop    r12
00284734: pop    rdi
00284735: pop    rsi
00284736: pop    rbx
00284737: ret    
00284738: call   0x182f60c50
0028473d: nop    
0028473e: call   0x182f60c50
00284743: nop    
00284744: call   0x182f60c50
00284749: call   0x182f60c50
0028474e: nop    
0028474f: call   0x182f60ce0
00284754: call   0x182f60c50
00284759: nop    
0028475a: call   0x182f60c50
0028475f: call   0x182f60c50
00284764: call   0x182f60c50
00284769: call   0x182f60c50
0028476e: call   0x182f60c50
00284773: call   0x182f60c50
00284778: call   0x182f60c50
0028477d: call   0x182f60c50
00284782: call   0x182f60c50
00284787: call   0x182f60c50
0028478c: call   0x182f60c50
00284791: call   0x182f60c50
00284796: call   0x182f60c50
0028479b: nop    
0028479c: call   0x182f60c50
002847a1: nop    
002847a2: call   0x182f60ce0
002847a7: call   0x182f60c50
002847ac: nop    
002847ad: call   0x182f60ce0
002847b2: int3   
002847b3: call   0x182f60c50
002847b8: int3   
002847b9: call   0x182f60c50
002847be: int3   
002847bf: int3   
