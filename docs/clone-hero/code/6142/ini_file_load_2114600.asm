02114600: push   rdi
02114602: sub    rsp, 0x30
02114606: cmp    byte ptr [rip + 0x1e04f08], 0            ; [0x3f19515] (bss)
0211460d: mov    rdi, rcx
02114610: jne    0x182114655
02114612: lea    rcx, [rip + 0x1bd199f]                   ; [0x3ce5fb8] metamethod:Method$System.Collections.Concurrent.ConcurrentDictionary<string, string>.TryGetValue()
02114619: call   0x182f609b0
0211461e: lea    rcx, [rip + 0x1bd1b13]                   ; [0x3ce6138] metamethod:Method$System.Collections.Concurrent.ConcurrentDictionary<string, string>.get_Item()
02114625: call   0x182f609b0
0211462a: lea    rcx, [rip + 0x1bf9937]                   ; [0x3d0df68] meta:ʲʷʽʹʺʴˀʵʽˁʻ_TypeInfo
02114631: call   0x182f609b0
02114636: lea    rcx, [rip + 0x1b8705b]                   ; [0x3c9b698] meta:ʼʿʺʿʹʳʹʶʹʹʼ_TypeInfo
0211463d: call   0x182f609b0
02114642: lea    rcx, [rip + 0x1bbd6cf]                   ; [0x3cd1d18] str:'%internal%'
02114649: call   0x182f609b0
0211464e: mov    byte ptr [rip + 0x1e04ec0], 1            ; [0x3f19515] (bss)
02114655: mov    rax, qword ptr [rip + 0x1bf990c]         ; [0x3d0df68] meta:ʲʷʽʹʺʴˀʵʽˁʻ_TypeInfo
0211465c: mov    qword ptr [rsp + 0x40], 0
02114665: cmp    dword ptr [rax + 0xe0], 0
0211466c: jne    0x18211467d
0211466e: mov    rcx, rax
02114671: call   0x182f60cf0
02114676: mov    rax, qword ptr [rip + 0x1bf98eb]         ; [0x3d0df68] meta:ʲʷʽʹʺʴˀʵʽˁʻ_TypeInfo
0211467d: mov    rax, qword ptr [rax + 0xb8]
02114684: mov    qword ptr [rsp + 0x48], rbx
02114689: mov    rcx, qword ptr [rax + 8]
0211468d: test   rcx, rcx
02114690: je     0x182114832
02114696: mov    r9, qword ptr [rip + 0x1bd191b]          ; [0x3ce5fb8] metamethod:Method$System.Collections.Concurrent.ConcurrentDictionary<string, string>.TryGetValue()
0211469d: lea    r8, [rsp + 0x40]
021146a2: mov    rdx, rdi
021146a5: call   0x181316fc0                              ; System.Collections.Concurrent.ConcurrentDictionary<object, object>$$TryGetValue
021146aa: test   al, al
021146ac: je     0x182114825
021146b2: mov    rcx, qword ptr [rip + 0x1b86fdf]         ; [0x3c9b698] meta:ʼʿʺʿʹʳʹʶʹʹʼ_TypeInfo
021146b9: call   0x182f60c00
021146be: xor    edx, edx
021146c0: mov    rcx, rax
021146c3: mov    rbx, rax
021146c6: call   0x18216a330                              ; ʼʿʺʿʹʳʹʶʹʹʼ$$.ctor
021146cb: mov    rdx, qword ptr [rip + 0x1bbd646]         ; [0x3cd1d18] str:'%internal%'
021146d2: xor    r8d, r8d
021146d5: mov    rcx, qword ptr [rsp + 0x40]
021146da: call   0x181981570                              ; System.String$$op_Equality
021146df: test   al, al
021146e1: jne    0x18211476e
021146e7: mov    rcx, qword ptr [rsp + 0x40]
021146ec: xor    edx, edx
021146ee: call   0x181b1ab40                              ; System.IO.File$$Exists
021146f3: test   al, al
021146f5: je     0x182114817
021146fb: mov    rcx, qword ptr [rip + 0x1bf9866]         ; [0x3d0df68] meta:ʲʷʽʹʺʴˀʵʽˁʻ_TypeInfo
02114702: cmp    dword ptr [rcx + 0xe0], 0
02114709: jne    0x182114710
0211470b: call   0x182f60cf0
02114710: cmp    byte ptr [rip + 0x1e04e8e], 0            ; [0x3f195a5] (bss)
02114717: jne    0x18211472c
02114719: lea    rcx, [rip + 0x1bf9848]                   ; [0x3d0df68] meta:ʲʷʽʹʺʴˀʵʽˁʻ_TypeInfo
02114720: call   0x182f609b0
02114725: mov    byte ptr [rip + 0x1e04e79], 1            ; [0x3f195a5] (bss)
0211472c: mov    rcx, qword ptr [rip + 0x1bf9835]         ; [0x3d0df68] meta:ʲʷʽʹʺʴˀʵʽˁʻ_TypeInfo
02114733: cmp    dword ptr [rcx + 0xe0], 0
0211473a: jne    0x182114741
0211473c: call   0x182f60cf0
02114741: mov    rax, qword ptr [rip + 0x1bf9820]         ; [0x3d0df68] meta:ʲʷʽʹʺʴˀʵʽˁʻ_TypeInfo
02114748: mov    rcx, qword ptr [rax + 0xb8]
0211474f: mov    rax, qword ptr [rcx + 0x20]
02114753: test   rax, rax
02114756: je     0x182114832
0211475c: mov    r8, qword ptr [rax + 0x28]
02114760: mov    rdx, qword ptr [rsp + 0x40]
02114765: mov    rcx, qword ptr [rax + 0x40]
02114769: call   qword ptr [rax + 0x18]
0211476c: jmp    0x1821147b0
0211476e: mov    rax, qword ptr [rip + 0x1bf97f3]         ; [0x3d0df68] meta:ʲʷʽʹʺʴˀʵʽˁʻ_TypeInfo
02114775: cmp    dword ptr [rax + 0xe0], 0
0211477c: jne    0x18211478d
0211477e: mov    rcx, rax
02114781: call   0x182f60cf0
02114786: mov    rax, qword ptr [rip + 0x1bf97db]         ; [0x3d0df68] meta:ʲʷʽʹʺʴˀʵʽˁʻ_TypeInfo
0211478d: mov    rax, qword ptr [rax + 0xb8]
02114794: mov    rcx, qword ptr [rax + 0x10]
02114798: test   rcx, rcx
0211479b: je     0x182114832
021147a1: mov    r8, qword ptr [rip + 0x1bd1990]          ; [0x3ce6138] metamethod:Method$System.Collections.Concurrent.ConcurrentDictionary<string, string>.get_Item()
021147a8: mov    rdx, rdi
021147ab: call   0x18131b8e0                              ; System.Collections.Concurrent.ConcurrentDictionary<object, object>$$get_Item
021147b0: cmp    byte ptr [rip + 0x1df79a4], 0            ; [0x3f0c15b] (bss)
021147b7: mov    rdi, rax
021147ba: jne    0x1821147cf
021147bc: lea    rcx, [rip + 0x1b8cde5]                   ; [0x3ca15a8] metamethod:Method$System.ReadOnlySpan<char>..ctor()
021147c3: call   0x182f609b0
021147c8: mov    byte ptr [rip + 0x1df798c], 1            ; [0x3f0c15b] (bss)
021147cf: test   rdi, rdi
021147d2: je     0x1821147f9
021147d4: xor    edx, edx
021147d6: mov    dword ptr [rsp + 0x2c], 0
021147de: mov    rcx, rdi
021147e1: call   0x1819829d0                              ; System.String$$GetRawStringData
021147e6: mov    qword ptr [rsp + 0x20], rax
021147eb: mov    eax, dword ptr [rdi + 0x10]
021147ee: mov    dword ptr [rsp + 0x28], eax
021147f2: movaps xmm0, xmmword ptr [rsp + 0x20]
021147f7: jmp    0x1821147fc
021147f9: xorps  xmm0, xmm0
021147fc: test   rbx, rbx
021147ff: je     0x182114832
02114801: xor    r8d, r8d
02114804: movdqa xmmword ptr [rsp + 0x20], xmm0
0211480a: lea    rdx, [rsp + 0x20]
0211480f: mov    rcx, rbx
02114812: call   0x1821695e0                              ; ʼʿʺʿʹʳʹʶʹʹʼ$$ˀʷʳʵʸʼˀʷʵʷʶ
02114817: mov    rax, rbx
0211481a: mov    rbx, qword ptr [rsp + 0x48]
0211481f: add    rsp, 0x30
02114823: pop    rdi
02114824: ret    
02114825: mov    rbx, qword ptr [rsp + 0x48]
0211482a: xor    eax, eax
0211482c: add    rsp, 0x30
02114830: pop    rdi
02114831: ret    
02114832: call   0x182f60c50
02114837: int3   
