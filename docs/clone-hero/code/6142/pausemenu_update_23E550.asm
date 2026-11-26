0023e550: push   rbx
0023e552: sub    rsp, 0x20
0023e556: cmp    byte ptr [rip + 0x3cce961], 0            ; [0x3f0cebe] (bss)
0023e55d: mov    rbx, rcx
0023e560: jne    0x18023e575
0023e562: lea    rcx, [rip + 0x3a97d77]                   ; [0x3cd62e0] metamethod:Method$System.Collections.Generic.List<ʼʿʲˀʼˀʵʹʼʳʾ>.get_Item()
0023e569: call   0x182f609b0
0023e56e: mov    byte ptr [rip + 0x3cce949], 1            ; [0x3f0cebe] (bss)
0023e575: mov    rax, qword ptr [rbx + 0x120]
0023e57c: mov    qword ptr [rsp + 0x30], rdi
0023e581: test   rax, rax
0023e584: je     0x18023e659
