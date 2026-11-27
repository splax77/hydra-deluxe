0028aec0: mov    qword ptr [rsp + 8], rbx
0028aec5: push   rdi
0028aec6: sub    rsp, 0x20
0028aeca: cmp    byte ptr [rip + 0x3c82852], 0            ; [0x3f0d723] (bss)
0028aed1: jne    0x18028af46
0028aed3: lea    rcx, [rip + 0x3a590a6]                   ; [0x3ce3f80] meta:System.IO.EnumerationOptions_TypeInfo
0028aeda: call   0x182f609b0
0028aedf: lea    rcx, [rip + 0x3a51caa]                   ; [0x3cdcb90] metamethod:Method$System.Collections.Generic.HashSet<string>..ctor()
0028aee6: call   0x182f609b0
0028aeeb: lea    rcx, [rip + 0x3a3a9e6]                   ; [0x3cc58d8] meta:System.Collections.Generic.HashSet<string>_TypeInfo
0028aef2: call   0x182f609b0
0028aef7: lea    rcx, [rip + 0x3a27cb2]                   ; [0x3cb2bb0] meta:object_TypeInfo
0028aefe: call   0x182f609b0
0028af03: lea    rcx, [rip + 0x3a4c70e]                   ; [0x3cd7618] meta:System.StringComparer_TypeInfo
0028af0a: call   0x182f609b0
0028af0f: lea    rcx, [rip + 0x3a1bf72]                   ; [0x3ca6e88] meta:string[]_TypeInfo
0028af16: call   0x182f609b0
0028af1b: lea    rcx, [rip + 0x3a0e65e]                   ; [0x3c99580] meta:ʺˀʹʻˀʾʸʻʾʽʺ_TypeInfo
0028af22: call   0x182f609b0
0028af27: lea    rcx, [rip + 0x3a6364a]                   ; [0x3cee578] str:'.chart'
0028af2e: call   0x182f609b0
0028af33: lea    rcx, [rip + 0x3a643be]                   ; [0x3cef2f8] str:'.mid'
0028af3a: call   0x182f609b0
0028af3f: mov    byte ptr [rip + 0x3c827dd], 1            ; [0x3f0d723] (bss)
0028af46: mov    rcx, qword ptr [rip + 0x3a4c6cb]         ; [0x3cd7618] meta:System.StringComparer_TypeInfo
0028af4d: cmp    dword ptr [rcx + 0xe0], 0
0028af54: jne    0x18028af5b
0028af56: call   0x182f60cf0
0028af5b: cmp    byte ptr [rip + 0x3c827ec], 0            ; [0x3f0d74e] (bss)
0028af62: jne    0x18028af77
0028af64: lea    rcx, [rip + 0x3a4c6ad]                   ; [0x3cd7618] meta:System.StringComparer_TypeInfo
0028af6b: call   0x182f609b0
0028af70: mov    byte ptr [rip + 0x3c827d7], 1            ; [0x3f0d74e] (bss)
0028af77: mov    rcx, qword ptr [rip + 0x3a4c69a]         ; [0x3cd7618] meta:System.StringComparer_TypeInfo
0028af7e: cmp    dword ptr [rcx + 0xe0], 0
0028af85: jne    0x18028af8c
0028af87: call   0x182f60cf0
0028af8c: mov    rax, qword ptr [rip + 0x3a4c685]         ; [0x3cd7618] meta:System.StringComparer_TypeInfo
0028af93: mov    rcx, qword ptr [rax + 0xb8]
0028af9a: mov    rbx, qword ptr [rcx + 8]
0028af9e: mov    rcx, qword ptr [rip + 0x3a3a933]         ; [0x3cc58d8] meta:System.Collections.Generic.HashSet<string>_TypeInfo
0028afa5: call   0x182f60c00
0028afaa: mov    r8, qword ptr [rip + 0x3a51bdf]          ; [0x3cdcb90] metamethod:Method$System.Collections.Generic.HashSet<string>..ctor()
0028afb1: mov    rdx, rbx
0028afb4: mov    rcx, rax
0028afb7: mov    rdi, rax
0028afba: call   0x18174de40                              ; System.Collections.Generic.HashSet<object>$$.ctor
0028afbf: mov    rcx, qword ptr [rip + 0x3a0e5ba]         ; [0x3c99580] meta:ʺˀʹʻˀʾʸʻʾʽʺ_TypeInfo
0028afc6: mov    rdx, qword ptr [rcx + 0xb8]
0028afcd: mov    qword ptr [rdx], rdi
0028afd0: mov    rdx, rdi
0028afd3: mov    rcx, qword ptr [rip + 0x3a0e5a6]         ; [0x3c99580] meta:ʺˀʹʻˀʾʸʻʾʽʺ_TypeInfo
0028afda: mov    rcx, qword ptr [rcx + 0xb8]
0028afe1: call   0x182f5fc00
0028afe6: mov    rcx, qword ptr [rip + 0x3a58f93]         ; [0x3ce3f80] meta:System.IO.EnumerationOptions_TypeInfo
0028afed: call   0x182f60c00
0028aff2: xor    edx, edx
0028aff4: mov    rcx, rax
0028aff7: mov    rbx, rax
0028affa: call   0x181b12ea0                              ; System.IO.EnumerationOptions$$.ctor
0028afff: test   rbx, rbx
0028b002: je     0x18028b115
0028b008: mov    word ptr [rbx + 0x10], 0x101
0028b00e: mov    dword ptr [rbx + 0x18], 0
0028b015: mov    rcx, qword ptr [rip + 0x3a0e564]         ; [0x3c99580] meta:ʺˀʹʻˀʾʸʻʾʽʺ_TypeInfo
0028b01c: mov    rdx, qword ptr [rcx + 0xb8]
0028b023: mov    qword ptr [rdx + 8], rbx
0028b027: mov    rdx, rbx
0028b02a: mov    rcx, qword ptr [rip + 0x3a0e54f]         ; [0x3c99580] meta:ʺˀʹʻˀʾʸʻʾʽʺ_TypeInfo
0028b031: mov    rcx, qword ptr [rcx + 0xb8]
0028b038: add    rcx, 8
0028b03c: call   0x182f5fc00
0028b041: mov    rcx, qword ptr [rip + 0x3a1be40]         ; [0x3ca6e88] meta:string[]_TypeInfo
0028b048: mov    edx, 2
0028b04d: call   0x182f5fc80
0028b052: mov    rbx, rax
0028b055: test   rax, rax
0028b058: je     0x18028b115
0028b05e: cmp    dword ptr [rax + 0x18], 0
0028b062: jbe    0x18028b11b
0028b068: mov    rdx, qword ptr [rip + 0x3a64289]         ; [0x3cef2f8] str:'.mid'
0028b06f: lea    rcx, [rax + 0x20]
0028b073: mov    qword ptr [rax + 0x20], rdx
0028b077: call   0x182f5fc00
0028b07c: cmp    dword ptr [rbx + 0x18], 1
0028b080: jbe    0x18028b11b
0028b086: mov    rdx, qword ptr [rip + 0x3a634eb]         ; [0x3cee578] str:'.chart'
0028b08d: lea    rcx, [rbx + 0x28]
0028b091: mov    qword ptr [rbx + 0x28], rdx
0028b095: call   0x182f5fc00
0028b09a: mov    rax, qword ptr [rip + 0x3a0e4df]         ; [0x3c99580] meta:ʺˀʹʻˀʾʸʻʾʽʺ_TypeInfo
0028b0a1: mov    rdx, rbx
0028b0a4: mov    rcx, qword ptr [rax + 0xb8]
0028b0ab: mov    qword ptr [rcx + 0x10], rbx
0028b0af: mov    rax, qword ptr [rip + 0x3a0e4ca]         ; [0x3c99580] meta:ʺˀʹʻˀʾʸʻʾʽʺ_TypeInfo
0028b0b6: mov    rcx, qword ptr [rax + 0xb8]
0028b0bd: add    rcx, 0x10
0028b0c1: call   0x182f5fc00
0028b0c6: mov    rcx, qword ptr [rip + 0x3a27ae3]         ; [0x3cb2bb0] meta:object_TypeInfo
0028b0cd: call   0x182f60c00
0028b0d2: xor    edx, edx
0028b0d4: mov    rcx, rax
0028b0d7: mov    rbx, rax
0028b0da: call   0x180006d60                              ; System.Configuration.ConfigurationCollectionAttribute$$.ctor
0028b0df: mov    rcx, qword ptr [rip + 0x3a0e49a]         ; [0x3c99580] meta:ʺˀʹʻˀʾʸʻʾʽʺ_TypeInfo
0028b0e6: mov    rdx, qword ptr [rcx + 0xb8]
0028b0ed: mov    qword ptr [rdx + 0x18], rbx
0028b0f1: mov    rdx, rbx
0028b0f4: mov    rcx, qword ptr [rip + 0x3a0e485]         ; [0x3c99580] meta:ʺˀʹʻˀʾʸʻʾʽʺ_TypeInfo
0028b0fb: mov    rcx, qword ptr [rcx + 0xb8]
0028b102: add    rcx, 0x18
0028b106: mov    rbx, qword ptr [rsp + 0x30]
0028b10b: add    rsp, 0x20
0028b10f: pop    rdi
0028b110: jmp    0x182f5fc00
0028b115: call   0x182f60c50
0028b11a: int3   
0028b11b: call   0x182f60c40
0028b120: int3   
0028b121: int3   
