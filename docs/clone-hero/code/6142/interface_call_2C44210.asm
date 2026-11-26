02c44210: mov    qword ptr [rsp + 8], rbx
02c44215: push   rdi
02c44216: sub    rsp, 0x20
02c4421a: mov    rbx, qword ptr [r8]
02c4421d: xor    eax, eax
02c4421f: mov    rdi, r8
02c44222: movzx  r10d, word ptr [rbx + 0x12e]
02c4422a: cmp    ax, r10w
02c4422e: jae    0x182c44257
02c44230: mov    r11, qword ptr [rbx + 0xb0]
02c44237: xor    r9d, r9d
02c4423a: nop    word ptr [rax + rax]
02c44240: movzx  eax, r9w
02c44244: add    rax, rax
02c44247: cmp    qword ptr [r11 + rax*8], rdx
02c4424b: je     0x182c44277
02c4424d: inc    r9w
02c44251: cmp    r9w, r10w
02c44255: jb     0x182c44240
02c44257: movzx  r8d, cx
02c4425b: mov    rcx, rdi
02c4425e: call   0x182f65070
02c44263: mov    rdx, qword ptr [rax + 8]
02c44267: mov    rcx, rdi
02c4426a: mov    rbx, qword ptr [rsp + 0x30]
02c4426f: add    rsp, 0x20
02c44273: pop    rdi
02c44274: jmp    qword ptr [rax]
02c44277: movzx  edx, r9w
02c4427b: add    rdx, rdx
02c4427e: movzx  ecx, cx
02c44281: mov    eax, dword ptr [r11 + rdx*8 + 8]
02c44286: add    eax, ecx
02c44288: cdqe   
02c4428a: shl    rax, 4
02c4428e: add    rax, 0x138
02c44294: add    rax, rbx
02c44297: jmp    0x182c44263
02c44299: int3   
