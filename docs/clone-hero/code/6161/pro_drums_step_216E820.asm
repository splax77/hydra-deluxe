0216e820: push   rdi
0216e822: sub    rsp, 0x20
0216e826: cmp    byte ptr [rip + 0x1dc281a], 0            ; [0x3f31047] (bss)
0216e82d: mov    rdi, rcx
0216e830: jne    0x18216e851
0216e832: lea    rcx, [rip + 0x1b81b1f]                   ; [0x3cf0358] metamethod:Method$System.Collections.Generic.List<ʽʿʸʸʾʶʶʾʶʹʲ>.get_Count()
0216e839: call   0x182f719d0
0216e83e: lea    rcx, [rip + 0x1b81bd3]                   ; [0x3cf0418] metamethod:Method$System.Collections.Generic.List<ʽʿʸʸʾʶʶʾʶʹʲ>.get_Item()
0216e845: call   0x182f719d0
0216e84a: mov    byte ptr [rip + 0x1dc27f6], 1            ; [0x3f31047] (bss)
0216e851: mov    qword ptr [rsp + 0x30], rbx
0216e856: mov    qword ptr [rsp + 0x38], rbp
0216e85b: mov    qword ptr [rsp + 0x40], rsi
0216e860: test   rdi, rdi
0216e863: je     0x18216e931
0216e869: xor    ebx, ebx
0216e86b: cmp    dword ptr [rdi + 0x18], ebx
0216e86e: jle    0x18216e91c
0216e874: mov    esi, 0x20
0216e879: mov    ebp, 2
0216e87e: nop    
0216e880: mov    r8, qword ptr [rip + 0x1b81b91]          ; [0x3cf0418] metamethod:Method$System.Collections.Generic.List<ʽʿʸʸʾʶʶʾʶʹʲ>.get_Item()
0216e887: mov    edx, ebx
0216e889: mov    rcx, rdi
0216e88c: call   0x180739900                              ; System.Collections.Generic.List<object>$$System.Collections.IList.get_Item
0216e891: test   rax, rax
0216e894: je     0x18216e931
0216e89a: xor    edx, edx
0216e89c: mov    rcx, rax
0216e89f: call   0x182188e80                              ; ʽʿʸʸʾʶʶʾʶʹʲ$$ʷʶʳˀˀʸʿʷʲʷʷ
0216e8a4: test   al, al
0216e8a6: je     0x18216e911
0216e8a8: mov    r8, qword ptr [rip + 0x1b81b69]          ; [0x3cf0418] metamethod:Method$System.Collections.Generic.List<ʽʿʸʸʾʶʶʾʶʹʲ>.get_Item()
0216e8af: mov    edx, ebx
0216e8b1: mov    rcx, rdi
0216e8b4: call   0x180739900                              ; System.Collections.Generic.List<object>$$System.Collections.IList.get_Item
0216e8b9: test   rax, rax
0216e8bc: je     0x18216e931
0216e8be: movzx  eax, word ptr [rax + 0x80]
0216e8c5: cmp    ax, bp
0216e8c8: jne    0x18216e8e9
0216e8ca: mov    r8, qword ptr [rip + 0x1b81b47]          ; [0x3cf0418] metamethod:Method$System.Collections.Generic.List<ʽʿʸʸʾʶʶʾʶʹʲ>.get_Item()
0216e8d1: mov    edx, ebx
0216e8d3: mov    rcx, rdi
0216e8d6: call   0x180739900                              ; System.Collections.Generic.List<object>$$System.Collections.IList.get_Item
0216e8db: test   rax, rax
0216e8de: je     0x18216e931
0216e8e0: mov    word ptr [rax + 0x80], si
0216e8e7: jmp    0x18216e911
0216e8e9: cmp    ax, 4
0216e8ed: je     0x18216e8f4
0216e8ef: cmp    ax, si
0216e8f2: jne    0x18216e911
0216e8f4: mov    r8, qword ptr [rip + 0x1b81b1d]          ; [0x3cf0418] metamethod:Method$System.Collections.Generic.List<ʽʿʸʸʾʶʶʾʶʹʲ>.get_Item()
0216e8fb: mov    edx, ebx
0216e8fd: mov    rcx, rdi
0216e900: call   0x180739900                              ; System.Collections.Generic.List<object>$$System.Collections.IList.get_Item
0216e905: test   rax, rax
0216e908: je     0x18216e931
0216e90a: mov    word ptr [rax + 0x80], bp
0216e911: inc    ebx
0216e913: cmp    ebx, dword ptr [rdi + 0x18]
0216e916: jl     0x18216e880
0216e91c: mov    rsi, qword ptr [rsp + 0x40]
0216e921: mov    rbp, qword ptr [rsp + 0x38]
0216e926: mov    rbx, qword ptr [rsp + 0x30]
0216e92b: add    rsp, 0x20
0216e92f: pop    rdi
0216e930: ret    
0216e931: call   0x182f71c70
0216e936: int3   
0216e937: int3   
