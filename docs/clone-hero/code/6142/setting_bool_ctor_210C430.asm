0210c430: sub    rsp, 0x58
0210c434: movups xmm0, xmmword ptr [rdx]
0210c437: xor    eax, eax
0210c439: movzx  r9d, r9b
0210c43d: mov    qword ptr [rsp + 0x38], rax
0210c442: lea    rdx, [rsp + 0x40]
0210c447: mov    dword ptr [rsp + 0x30], 1
0210c44f: mov    dword ptr [rsp + 0x28], 1
0210c457: mov    dword ptr [rsp + 0x20], eax
0210c45b: movaps xmmword ptr [rsp + 0x40], xmm0
0210c460: call   0x182116210                              ; ʲʽˀʲʾʿʷʴʼʴʶ$$.ctor
0210c465: add    rsp, 0x58
0210c469: ret    
0210c46a: int3   
