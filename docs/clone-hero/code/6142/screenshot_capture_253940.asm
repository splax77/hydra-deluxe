00253940: push   rbx
00253942: push   rbp
00253943: push   rsi
00253944: push   r12
00253946: push   r13
00253948: push   r14
0025394a: push   r15
0025394c: sub    rsp, 0x50
00253950: cmp    byte ptr [rip + 0x3cb9608], 0            ; [0x3f0cf5f] (bss)
00253957: mov    rsi, r9
0025395a: mov    r13d, r8d
0025395d: mov    rbp, rdx
00253960: mov    r12, rcx
00253963: jne    0x180253a0c
00253969: lea    rcx, [rip + 0x3a83ba0]                   ; [0x3cd7510] meta:System.DateTime_TypeInfo
00253970: call   0x182f609b0
00253975: lea    rcx, [rip + 0x3abadbc]                   ; [0x3d0e738] meta:int_TypeInfo
0025397c: call   0x182f609b0
00253981: lea    rcx, [rip + 0x3a5e960]                   ; [0x3cb22e8] metamethod:Method$UnityEngine.Object.FindObjectsByType<ScaleWorldSpaceCanvas>()
00253988: call   0x182f609b0
0025398d: lea    rcx, [rip + 0x3a5f2d4]                   ; [0x3cb2c68] meta:UnityEngine.Object_TypeInfo
00253994: call   0x182f609b0
00253999: lea    rcx, [rip + 0x3a637b0]                   ; [0x3cb7150] meta:System.IO.Path_TypeInfo
002539a0: call   0x182f609b0
002539a5: lea    rcx, [rip + 0x3a8d25c]                   ; [0x3ce0c08] meta:UnityEngine.Texture2D_TypeInfo
002539ac: call   0x182f609b0
002539b1: lea    rcx, [rip + 0x3aba960]                   ; [0x3d0e318] meta:ʲʻʳˀʸʵʹʳʸʴʸ_TypeInfo
002539b8: call   0x182f609b0
002539bd: lea    rcx, [rip + 0x3a44e84]                   ; [0x3c98848] meta:ʹʾʽʼʷʲʴʸʷʼˁ_TypeInfo
002539c4: call   0x182f609b0
002539c9: lea    rcx, [rip + 0x3a94b68]                   ; [0x3ce8538] metamethod:Method$System.ValueTuple<string, Texture2D>..ctor()
002539d0: call   0x182f609b0
002539d5: lea    rcx, [rip + 0x3a6676c]                   ; [0x3cba148] str:' '
002539dc: call   0x182f609b0
002539e1: lea    rcx, [rip + 0x3aaf8e8]                   ; [0x3d032d0] str:'yyyyMMddHHmmss'
002539e8: call   0x182f609b0
002539ed: lea    rcx, [rip + 0x3a91a34]                   ; [0x3ce5428] str:'-'
002539f4: call   0x182f609b0
002539f9: lea    rcx, [rip + 0x3a75110]                   ; [0x3cc8b10] str:'clonehero-{0}-{1}-{2}.png'
00253a00: call   0x182f609b0
00253a05: mov    byte ptr [rip + 0x3cb9553], 1            ; [0x3f0cf5f] (bss)
00253a0c: xor    ebx, ebx
00253a0e: mov    qword ptr [rsp + 0x98], rdi
00253a16: xor    r9d, r9d
00253a19: mov    qword ptr [rsp + 0xa8], rbx
00253a21: mov    edx, 0x438
00253a26: mov    qword ptr [rsp + 0x30], rbx
00253a2b: mov    ecx, 0x780
00253a30: mov    r8d, 0x18
00253a36: call   0x18286ec50                              ; UnityEngine.RenderTexture$$GetTemporary
00253a3b: mov    rcx, qword ptr [rip + 0x3a8d1c6]         ; [0x3ce0c08] meta:UnityEngine.Texture2D_TypeInfo
00253a42: mov    r15, rax
00253a45: call   0x182f60c00
00253a4a: mov    edx, 0x780
00253a4f: mov    qword ptr [rsp + 0x28], rbx
00253a54: mov    r9d, 4
00253a5a: mov    dword ptr [rsp + 0x20], ebx
00253a5e: mov    r8d, 0x438
00253a64: mov    rcx, rax
00253a67: mov    r14, rax
00253a6a: call   0x182873ae0                              ; UnityEngine.Texture2D$$.ctor
00253a6f: test   rsi, rsi
00253a72: je     0x180253d1d
00253a78: xor    r8d, r8d
00253a7b: mov    rdx, r15
00253a7e: mov    rcx, rsi
00253a81: call   0x18285bb90                              ; UnityEngine.Camera$$set_targetTexture
00253a86: xor    edx, edx
00253a88: mov    rcx, rsi
00253a8b: call   0x18285acc0                              ; UnityEngine.Camera$$ResetAspect
00253a90: mov    rcx, qword ptr [rip + 0x3a5f1d1]         ; [0x3cb2c68] meta:UnityEngine.Object_TypeInfo
00253a97: cmp    dword ptr [rcx + 0xe0], ebx
00253a9d: jne    0x180253aa4
00253a9f: call   0x182f60cf0
00253aa4: mov    rdx, qword ptr [rip + 0x3a5e83d]         ; [0x3cb22e8] metamethod:Method$UnityEngine.Object.FindObjectsByType<ScaleWorldSpaceCanvas>()
00253aab: xor    ecx, ecx
00253aad: call   0x1804e6450                              ; UnityEngine.Object$$FindObjectsByType<object>
00253ab2: mov    rdi, rax
00253ab5: test   rax, rax
00253ab8: je     0x180253d1d
00253abe: xor    eax, eax
00253ac0: cmp    eax, dword ptr [rdi + 0x18]
00253ac3: jge    0x180253aec
00253ac5: cmp    ebx, dword ptr [rdi + 0x18]
00253ac8: jae    0x180253d23
00253ace: movsxd rax, ebx
00253ad1: mov    rcx, qword ptr [rdi + rax*8 + 0x20]
00253ad6: test   rcx, rcx
00253ad9: je     0x180253d1d
00253adf: xor    edx, edx
00253ae1: call   0x1801b40b0                              ; System.Xml.XmlNode$$get_LastChild
00253ae6: inc    ebx
00253ae8: mov    eax, ebx
00253aea: jmp    0x180253ac0
00253aec: xor    ecx, ecx
00253aee: call   0x182a9fd30                              ; UnityEngine.Canvas$$ForceUpdateCanvases
00253af3: xor    edx, edx
00253af5: mov    rcx, rsi
00253af8: call   0x18285ac80                              ; UnityEngine.Camera$$Render
00253afd: xor    edx, edx
00253aff: mov    rcx, r15
00253b02: call   0x18286f4c0                              ; UnityEngine.RenderTexture$$set_active
00253b07: test   r14, r14
00253b0a: je     0x180253d29
00253b10: movdqa xmm0, xmmword ptr [rip + 0x2e11d68]      ; [0x3065880] xmm dbl=(0.0, 1.357680606377288e+22) flt=(0.0, 0.0, 1920.0, 1080.0)
00253b18: lea    rdx, [rsp + 0x40]
00253b1d: xor    r9d, r9d
00253b20: movaps xmmword ptr [rsp + 0x40], xmm0
00253b25: xor    r8d, r8d
00253b28: mov    qword ptr [rsp + 0x20], 0
00253b31: mov    rcx, r14
00253b34: call   0x182873300                              ; UnityEngine.Texture2D$$ReadPixels
00253b39: xor    r8d, r8d
00253b3c: xor    edx, edx
00253b3e: mov    rcx, rsi
00253b41: call   0x18285bb90                              ; UnityEngine.Camera$$set_targetTexture
00253b46: xor    edx, edx
00253b48: xor    ecx, ecx
00253b4a: call   0x18286f4c0                              ; UnityEngine.RenderTexture$$set_active
00253b4f: xor    edx, edx
00253b51: mov    rcx, rsi
00253b54: call   0x18285acc0                              ; UnityEngine.Camera$$ResetAspect
00253b59: xor    edx, edx
00253b5b: mov    rcx, r15
00253b5e: call   0x18286f440                              ; UnityEngine.RenderTexture$$ReleaseTemporary
00253b63: xor    edx, edx
00253b65: mov    rcx, r14
00253b68: call   0x182872ed0                              ; UnityEngine.Texture2D$$GetPixels32
00253b6d: xor    edx, edx
00253b6f: mov    qword ptr [rsp + 0xa8], rax
00253b77: mov    rcx, rbp
00253b7a: call   0x180251b60                              ; ʽʳʿˀʿˁʵʳʾʽʶ$$ʵʵʵʿʾʿʿʷʳʿˀ
00253b7f: mov    rcx, qword ptr [rip + 0x3aba792]         ; [0x3d0e318] meta:ʲʻʳˀʸʵʹʳʸʴʸ_TypeInfo
00253b86: mov    rbx, rax
00253b89: call   0x182f60c00
00253b8e: xor    r8d, r8d
00253b91: mov    rdx, rbx
00253b94: mov    rcx, rax
00253b97: mov    rdi, rax
00253b9a: call   0x180304f60                              ; ʲʻʳˀʸʵʹʳʸʴʸ$$.ctor
00253b9f: xor    r8d, r8d
00253ba2: lea    rdx, [rsp + 0xa8]
00253baa: mov    rcx, rdi
00253bad: call   0x1801edbd0                              ; ʲʶʳʺʲʸʶʸʿʴʿ$$ʶʼˀʽʾˁʳʸʿʸʽ
00253bb2: mov    rdx, qword ptr [rsp + 0xa8]
00253bba: xor    r8d, r8d
00253bbd: mov    rcx, r14
00253bc0: call   0x1828738a0                              ; UnityEngine.Texture2D$$SetPixels32
00253bc5: xor    edx, edx
00253bc7: mov    rcx, r14
00253bca: call   0x182872cd0                              ; UnityEngine.Texture2D$$Apply
00253bcf: xor    edx, edx
00253bd1: mov    rcx, r14
00253bd4: call   0x1828a0520                              ; UnityEngine.ImageConversion$$EncodeToPNG
00253bd9: mov    rcx, qword ptr [rip + 0x3a83930]         ; [0x3cd7510] meta:System.DateTime_TypeInfo
00253be0: mov    rsi, rax
00253be3: cmp    dword ptr [rcx + 0xe0], 0
00253bea: jne    0x180253bf1
00253bec: call   0x182f60cf0
00253bf1: xor    edx, edx
00253bf3: lea    rcx, [rbp + 0x40]
00253bf7: call   0x181b450f0                              ; System.DateTime$$ToLocalTime
00253bfc: mov    rdx, qword ptr [rip + 0x3aaf6cd]         ; [0x3d032d0] str:'yyyyMMddHHmmss'
00253c03: lea    rcx, [rsp + 0x30]
00253c08: xor    r8d, r8d
00253c0b: mov    qword ptr [rsp + 0x30], rax
00253c10: call   0x181b452b0                              ; System.DateTime$$ToString
00253c15: mov    rcx, qword ptr [rip + 0x3abab1c]         ; [0x3d0e738] meta:int_TypeInfo
00253c1c: lea    rdx, [rsp + 0x90]
00253c24: mov    rdi, qword ptr [rbp + 0x20]
00253c28: mov    rbx, rax
00253c2b: mov    dword ptr [rsp + 0x90], r13d
00253c33: call   0x182f5fbe0
00253c38: mov    rcx, qword ptr [rip + 0x3a74ed1]         ; [0x3cc8b10] str:'clonehero-{0}-{1}-{2}.png'
00253c3f: mov    r9, rax
00253c42: mov    r8, rbx
00253c45: mov    qword ptr [rsp + 0x20], 0
00253c4e: mov    rdx, rdi
00253c51: call   0x181982450                              ; System.String$$Format
00253c56: mov    rcx, qword ptr [rip + 0x3a44beb]         ; [0x3c98848] meta:ʹʾʽʼʷʲʴʸʷʼˁ_TypeInfo
00253c5d: mov    rbx, rax
00253c60: cmp    dword ptr [rcx + 0xe0], 0
00253c67: jne    0x180253c6e
00253c69: call   0x182f60cf0
00253c6e: xor    edx, edx
00253c70: mov    rcx, rbx
00253c73: call   0x1820fd890                              ; ʹʾʽʼʷʲʴʸʷʼˁ$$ʻʴʷʻʻʽˁʽʼʹʾ
00253c78: test   rax, rax
00253c7b: je     0x180253d29
00253c81: mov    r8, qword ptr [rip + 0x3a917a0]          ; [0x3ce5428] str:'-'
00253c88: xor    r9d, r9d
00253c8b: mov    rdx, qword ptr [rip + 0x3a664b6]         ; [0x3cba148] str:' '
00253c92: mov    rcx, rax
00253c95: call   0x181986d10                              ; System.String$$Replace
00253c9a: mov    rcx, qword ptr [rip + 0x3a634af]         ; [0x3cb7150] meta:System.IO.Path_TypeInfo
00253ca1: mov    rbx, rax
00253ca4: mov    rdi, qword ptr [rbp + 0x60]
00253ca8: cmp    dword ptr [rcx + 0xe0], 0
00253caf: jne    0x180253cb6
00253cb1: call   0x182f60cf0
00253cb6: xor    r8d, r8d
00253cb9: mov    rdx, rbx
00253cbc: mov    rcx, rdi
00253cbf: call   0x181b1eee0                              ; System.IO.Path$$Combine
00253cc4: lea    rcx, [rbp + 0x68]
00253cc8: mov    qword ptr [rbp + 0x68], rax
00253ccc: mov    rdx, rax
00253ccf: mov    rbx, rax
00253cd2: call   0x182f5fc00
00253cd7: xor    r8d, r8d
00253cda: mov    rdx, rsi
00253cdd: mov    rcx, rbx
00253ce0: call   0x181b1c420                              ; System.IO.File$$WriteAllBytes
00253ce5: xorps  xmm0, xmm0
00253ce8: mov    r8, r14
00253ceb: movups xmmword ptr [r12], xmm0
00253cf0: mov    r9, qword ptr [rip + 0x3a94841]          ; [0x3ce8538] metamethod:Method$System.ValueTuple<string, Texture2D>..ctor()
00253cf7: mov    rdx, rbx
00253cfa: mov    rcx, r12
00253cfd: call   0x1807fced0                              ; Microsoft.Extensions.Logging.LoggerMessage.LogValues<object>$$.ctor
00253d02: mov    rdi, qword ptr [rsp + 0x98]
00253d0a: mov    rax, r12
00253d0d: add    rsp, 0x50
00253d11: pop    r15
00253d13: pop    r14
00253d15: pop    r13
00253d17: pop    r12
00253d19: pop    rsi
00253d1a: pop    rbp
00253d1b: pop    rbx
00253d1c: ret    
00253d1d: call   0x182f60c50
00253d22: int3   
00253d23: call   0x182f60c40
00253d28: int3   
00253d29: call   0x182f60c50
00253d2e: int3   
00253d2f: int3   
