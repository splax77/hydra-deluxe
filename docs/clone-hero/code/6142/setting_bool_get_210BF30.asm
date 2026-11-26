0210bf30: push   rbx
0210bf32: sub    rsp, 0x20
0210bf36: cmp    byte ptr [rip + 0x1e0d4b7], 0            ; [0x3f193f4] (bss)
0210bf3d: mov    rbx, rcx
0210bf40: jne    0x18210bf55
0210bf42: lea    rcx, [rip + 0x1beaa57]                   ; [0x3cf69a0] metamethod:Method$ʹʶʿʹʲʳʲʲʼʵʶ<int>.ʴʾʶʹʳʷʸˀʳʼʽ()
0210bf49: call   0x182f609b0
0210bf4e: mov    byte ptr [rip + 0x1e0d49f], 1            ; [0x3f193f4] (bss)
0210bf55: test   rbx, rbx
0210bf58: je     0x18210bf67
0210bf5a: cmp    dword ptr [rbx + 0x10], 0
0210bf5e: seta   al
0210bf61: add    rsp, 0x20
0210bf65: pop    rbx
0210bf66: ret    
0210bf67: call   0x182f60c50
0210bf6c: int3   
0210bf6d: int3   
