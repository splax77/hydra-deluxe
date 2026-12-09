00fba900: mov    QWORD PTR [rsp+0x18],rbp
00fba905: push   rdi
00fba906: push   r14
00fba908: push   r15
00fba90a: sub    rsp,0x30
00fba90e: cmp    BYTE PTR [rip+0x2f56292],0x0        # 0x183f10ba7
00fba915: mov    r14,r9
00fba918: movzx  r15d,r8b
00fba91c: movzx  ebp,dl
00fba91f: mov    rdi,rcx
00fba922: jne    0x180fba943
00fba924: lea    rcx,[rip+0x2d1c8b5]        # 0x183cd71e0
00fba92b: call   0x182f609b0
00fba930: lea    rcx,[rip+0x2d1c969]        # 0x183cd72a0
00fba937: call   0x182f609b0
00fba93c: mov    BYTE PTR [rip+0x2f56264],0x1        # 0x183f10ba7
00fba943: movzx  eax,BYTE PTR [rdi+0x3f5]
00fba94a: mov    QWORD PTR [rsp+0x50],rbx
00fba94f: mov    QWORD PTR [rsp+0x58],rsi
00fba954: movaps XMMWORD PTR [rsp+0x20],xmm6
00fba959: mov    BYTE PTR [rdi+0x3f5],0x0
00fba960: test   al,al
00fba962: je     0x180fbaa30
00fba968: mov    ebx,DWORD PTR [rdi+0x54]
00fba96b: xor    edx,edx
00fba96d: mov    rcx,rdi
00fba970: call   0x1820f4f90
00fba975: test   rax,rax
00fba978: je     0x180fbab38
00fba97e: cmp    ebx,DWORD PTR [rax+0x18]
00fba981: jge    0x180fbaa30
00fba987: xor    edx,edx
00fba989: mov    rcx,rdi
00fba98c: call   0x1820f4f90
00fba991: test   rax,rax
00fba994: je     0x180fbab38
00fba99a: mov    r8,QWORD PTR [rip+0x2d1c8ff]        # 0x183cd72a0
00fba9a1: mov    rcx,rax
00fba9a4: mov    edx,DWORD PTR [rdi+0x54]
00fba9a7: call   0x180726570
00fba9ac: mov    rsi,rax
00fba9af: test   rax,rax
00fba9b2: je     0x180fbab38
00fba9b8: movsd  xmm6,QWORD PTR [rax+0x28]
00fba9bd: xor    edx,edx
00fba9bf: mov    rcx,rdi
00fba9c2: call   0x1820f6230
00fba9c7: xor    r8d,r8d
00fba9ca: subsd  xmm6,xmm0
00fba9ce: mov    rdx,rsi
00fba9d1: mov    rcx,rdi
00fba9d4: call   0x1820f3a90
00fba9d9: comisd xmm0,xmm6
00fba9dd: jb     0x180fbaa30
00fba9df: xorps  xmm0,XMMWORD PTR [rip+0x20a9f4a]        # 0x183064930
00fba9e6: comisd xmm6,xmm0
00fba9ea: jb     0x180fbaa30
00fba9ec: mov    rax,QWORD PTR [rdi]
