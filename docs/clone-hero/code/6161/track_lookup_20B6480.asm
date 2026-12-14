020b6480: push   rbx
020b6482: push   rbp
020b6483: push   rdi
020b6484: push   r14
020b6486: sub    rsp, 0x38
020b648a: cmp    byte ptr [rip + 0x1e7a7df], 0            ; [0x3f30c70] (bss)
020b6491: movzx  ebp, r8b
020b6495: movzx  r14d, dl
020b6499: mov    rbx, rcx
020b649c: jne    0x1820b64c9
020b649e: lea    rcx, [rip + 0x1c34113]                   ; [0x3cea5b8] metamethod:Method$System.Collections.Generic.List<ʷʿʽʽʵʻʶʹʼʼʺ>.get_Item()
020b64a5: call   0x182f719d0
020b64aa: lea    rcx, [rip + 0x1c341c7]                   ; [0x3cea678] metamethod:Method$System.Collections.Generic.List<ʷʿʽʽʵʻʶʹʼʼʺ>.set_Item()
020b64b1: call   0x182f719d0
020b64b6: lea    rcx, [rip + 0x1c5c693]                   ; [0x3d12b50] metamethod:Method$ˁʽˀʻʿʿʳʸʵʴʵ.ʺʳʵˀʺʻʳʳʲʼʸ<ʷʿʽʽʵʻʶʹʼʼʺ>.ʺʹʽʳʵʼʺʾʾʷʿ()
020b64bd: call   0x182f719d0
020b64c2: mov    byte ptr [rip + 0x1e7a7a7], 1            ; [0x3f30c70] (bss)
020b64c9: xor    r9d, r9d
020b64cc: movzx  r8d, r14b
020b64d0: movzx  edx, bpl
020b64d4: mov    rcx, rbx
020b64d7: call   0x180253ff0
020b64dc: mov    edi, eax
020b64de: cmp    eax, -1
020b64e1: je     0x1820b658c
020b64e7: mov    qword ptr [rsp + 0x60], rsi
020b64ec: mov    rsi, qword ptr [rbx + 0xd0]
020b64f3: test   rsi, rsi
020b64f6: je     0x1820b65d5
020b64fc: mov    r8, qword ptr [rip + 0x1c340b5]          ; [0x3cea5b8] metamethod:Method$System.Collections.Generic.List<ʷʿʽʽʵʻʶʹʼʼʺ>.get_Item()
020b6503: mov    edx, eax
020b6505: mov    rcx, rsi
020b6508: call   0x180739900                              ; System.Collections.Generic.List<object>$$System.Collections.IList.get_Item
020b650d: test   rax, rax
020b6510: jne    0x1820b6564
020b6512: mov    rcx, qword ptr [rbx + 0x20]
020b6516: test   rcx, rcx
020b6519: je     0x1820b65d5
020b651f: mov    rdx, qword ptr [rip + 0x1c5c62a]         ; [0x3d12b50] metamethod:Method$ˁʽˀʻʿʿʳʸʵʴʵ.ʺʳʵˀʺʻʳʳʲʼʸ<ʷʿʽʽʵʻʶʹʼʼʺ>.ʺʹʽʳʵʼʺʾʾʷʿ()
020b6526: call   0x180ff4e40                              ; ˁʽˀʻʿʿʳʸʵʴʵ.ʺʳʵˀʺʻʳʳʲʼʸ<object>$$ʺʹʽʳʵʼʺʾʾʷʿ
020b652b: test   rax, rax
020b652e: je     0x1820b65d5
020b6534: movzx  r9d, bpl
020b6538: mov    qword ptr [rsp + 0x20], 0
020b6541: movzx  r8d, r14b
020b6545: mov    rdx, rbx
020b6548: mov    rcx, rax
020b654b: call   0x1821576b0                              ; ʷʿʽʽʵʻʶʹʼʼʺ$$ʺʷʻʲʴʺʷʺʺʶʴ
020b6550: mov    r9, qword ptr [rip + 0x1c34121]          ; [0x3cea678] metamethod:Method$System.Collections.Generic.List<ʷʿʽʽʵʻʶʹʼʼʺ>.set_Item()
020b6557: mov    r8, rax
020b655a: mov    edx, edi
020b655c: mov    rcx, rsi
020b655f: call   0x180790e00                              ; System.Collections.Generic.List<object>$$set_Item
020b6564: mov    rcx, qword ptr [rbx + 0xd0]
020b656b: test   rcx, rcx
020b656e: je     0x1820b65d5
020b6570: mov    r8, qword ptr [rip + 0x1c34041]          ; [0x3cea5b8] metamethod:Method$System.Collections.Generic.List<ʷʿʽʽʵʻʶʹʼʼʺ>.get_Item()
020b6577: mov    edx, edi
020b6579: mov    rsi, qword ptr [rsp + 0x60]
020b657e: add    rsp, 0x38
020b6582: pop    r14
020b6584: pop    rdi
020b6585: pop    rbp
020b6586: pop    rbx
020b6587: jmp    0x180739900                              ; System.Collections.Generic.List<object>$$System.Collections.IList.get_Item
020b658c: lea    rcx, [rip + 0x1c18875]                   ; [0x3ccee08] meta:System.ArgumentException_TypeInfo
020b6593: call   0x182f719f0
020b6598: mov    rcx, rax
020b659b: call   0x182f71c20
020b65a0: lea    rcx, [rip + 0x1c07509]                   ; [0x3cbdab0] str:'Invalid difficulty'
020b65a7: mov    rbx, rax
020b65aa: call   0x182f719f0
020b65af: mov    rdx, rax
020b65b2: xor    r8d, r8d
020b65b5: mov    rcx, rbx
020b65b8: call   0x181a987b0                              ; System.ArgumentException$$.ctor
020b65bd: lea    rcx, [rip + 0x1c033e4]                   ; [0x3cb99a8] metamethod:Method$ˁʿʺʲʲʹˀʴʾʻʻ.ʼʶˁʴʶʴʶʳʷʷʹ()
020b65c4: call   0x182f719f0
020b65c9: mov    rdx, rax
020b65cc: mov    rcx, rbx
020b65cf: call   0x182f71c30
020b65d4: int3   
020b65d5: call   0x182f71c70
020b65da: int3   
020b65db: int3   
