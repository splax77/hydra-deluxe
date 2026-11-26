003607d0: push   rbx
003607d2: sub    rsp, 0x20
003607d6: cmp    byte ptr [rip + 0x3bad869], 0            ; [0x3f0e046] (bss)
003607dd: mov    rbx, rcx
003607e0: jne    0x180360801
003607e2: lea    rcx, [rip + 0x3956967]                   ; [0x3cb7150] meta:System.IO.Path_TypeInfo
003607e9: call   0x182f609b0
003607ee: lea    rcx, [rip + 0x398eb03]                   ; [0x3cef2f8] str:'.mid'
003607f5: call   0x182f609b0
003607fa: mov    byte ptr [rip + 0x3bad845], 1            ; [0x3f0e046] (bss)
00360801: cmp    byte ptr [rbx + 0x59], 0
00360805: jne    0x180360858
00360807: mov    rcx, qword ptr [rip + 0x3956942]         ; [0x3cb7150] meta:System.IO.Path_TypeInfo
0036080e: mov    qword ptr [rsp + 0x30], rdi
00360813: mov    rdi, qword ptr [rbx + 0x78]
00360817: cmp    dword ptr [rcx + 0xe0], 0
0036081e: jne    0x180360825
00360820: call   0x182f60cf0
00360825: xor    edx, edx
00360827: mov    rcx, rdi
0036082a: call   0x181b1fef0                              ; System.IO.Path$$GetExtension
0036082f: mov    rdi, qword ptr [rsp + 0x30]
00360834: test   rax, rax
00360837: je     0x180360862
00360839: mov    rdx, qword ptr [rip + 0x398eab8]         ; [0x3cef2f8] str:'.mid'
00360840: xor    r9d, r9d
00360843: mov    r8d, 5
00360849: mov    rcx, rax
0036084c: call   0x181981640                              ; System.String$$Equals
00360851: mov    byte ptr [rbx + 0x58], al
00360854: mov    byte ptr [rbx + 0x59], 1
00360858: movzx  eax, byte ptr [rbx + 0x58]
0036085c: add    rsp, 0x20
00360860: pop    rbx
00360861: ret    
00360862: call   0x182f60c50
00360867: int3   
00360868: int3   
