00fc40d0: lea    rcx,[rdi+0x3d8]
00fc40d7: mov    QWORD PTR [rdi+0x3d8],rdx
00fc40de: call   0x182f5fc00
00fc40e3: xor    edx,edx
00fc40e5: test   DWORD PTR [rdi+0x198],0x1000
00fc40ef: jbe    0x180fc4141
00fc40f1: movabs rax,0x3faae147ae147ae1
00fc40fb: mov    BYTE PTR [rdi+0x41],0x1
00fc40ff: mov    QWORD PTR [rdi+0x30],rax
00fc4103: movabs rax,0x3fb0e5604189374c
00fc410d: mov    QWORD PTR [rdi+0x358],rax
00fc4114: movabs rax,0x3fa1eb851eb851eb
00fc411e: mov    QWORD PTR [rdi+0x360],rax
00fc4125: movabs rax,0x3fa5810624dd2f1a
00fc412f: mov    QWORD PTR [rdi+0x368],rax
00fc4136: mov    QWORD PTR [rdi+0x370],rax
00fc413d: mov    QWORD PTR [rdi+0x38],rdx
00fc4141: test   DWORD PTR [rdi+0x198],0x80000
00fc414b: movsd  xmm0,QWORD PTR [rdi+0x30]
00fc4150: addsd  xmm0,xmm0
00fc4154: movsd  QWORD PTR [rdi+0x20],xmm0
00fc4159: jbe    0x180fc4161
