001641d0: sub    rsp, 0x38
001641d4: cmp    byte ptr [rip + 0x3da8594], 0            ; [0x3f0c76f] (bss)
001641db: jne    0x180164250
001641dd: lea    rcx, [rip + 0x3b51df4]                   ; [0x3cb5fd8] meta:UnityEngine.Application_TypeInfo
001641e4: call   0x182f609b0
001641e9: lea    rcx, [rip + 0x3b52f60]                   ; [0x3cb7150] meta:System.IO.Path_TypeInfo
001641f0: call   0x182f609b0
001641f5: lea    rcx, [rip + 0x3b7c94c]                   ; [0x3ce0b48] meta:UnityEngine.Texture_TypeInfo
001641fc: call   0x182f609b0
00164201: lea    rcx, [rip + 0x3b2ecc0]                   ; [0x3c92ec8] meta:ʴˀʽʲˀʽʿʽʴʵʴ_TypeInfo
00164208: call   0x182f609b0
0016420d: lea    rcx, [rip + 0x3b3006c]                   ; [0x3c94280] meta:ʵˁʼʾʽʶʵʹʴʸʻ_TypeInfo
00164214: call   0x182f609b0
00164219: lea    rcx, [rip + 0x3b92780]                   ; [0x3cf69a0] metamethod:Method$ʹʶʿʹʲʳʲʲʼʵʶ<int>.ʴʾʶʹʳʷʸˀʳʼʽ()
00164220: call   0x182f609b0
00164225: lea    rcx, [rip + 0x3b340f4]                   ; [0x3c98320] meta:ʹʺʽˁʽˁˀʼʶʷʼ_TypeInfo
0016422c: call   0x182f609b0
00164231: lea    rcx, [rip + 0x3b34610]                   ; [0x3c98848] meta:ʹʾʽʼʷʲʴʸʷʼˁ_TypeInfo
00164238: call   0x182f609b0
0016423d: lea    rcx, [rip + 0x3b48edc]                   ; [0x3cad120] str:'settings.ini'
00164244: call   0x182f609b0
00164249: mov    byte ptr [rip + 0x3da851f], 1            ; [0x3f0c76f] (bss)
00164250: xor    edx, edx
00164252: xor    ecx, ecx
00164254: call   0x182ae1040                              ; UnityEngine.Analytics.Analytics$$set_enabled
00164259: xor    edx, edx
0016425b: xor    ecx, ecx
0016425d: call   0x182ae0fa0                              ; UnityEngine.Analytics.Analytics$$set_deviceStatsEnabled
00164262: xor    edx, edx
00164264: mov    cl, 1
00164266: call   0x182ae1180                              ; UnityEngine.Analytics.Analytics$$set_limitUserTracking
0016426b: xor    edx, edx
0016426d: xor    ecx, ecx
0016426f: call   0x182ae10e0                              ; UnityEngine.Analytics.Analytics$$set_initializeOnStartup
00164274: mov    rcx, qword ptr [rip + 0x3b51d5d]         ; [0x3cb5fd8] meta:UnityEngine.Application_TypeInfo
0016427b: cmp    dword ptr [rcx + 0xe0], 0
00164282: jne    0x180164289
00164284: call   0x182f60cf0
00164289: mov    qword ptr [rsp + 0x40], rbx
0016428e: xor    ecx, ecx
00164290: mov    qword ptr [rsp + 0x48], rsi
00164295: mov    qword ptr [rsp + 0x30], rdi
0016429a: call   0x1828592c0                              ; UnityEngine.Application$$get_platform
0016429f: cmp    eax, 2
001642a2: jne    0x18016438b
001642a8: cmp    byte ptr [rip + 0x3da84c1], 0            ; [0x3f0c770] (bss)
001642af: jne    0x1801642e8
001642b1: lea    rcx, [rip + 0x3b51d20]                   ; [0x3cb5fd8] meta:UnityEngine.Application_TypeInfo
001642b8: call   0x182f609b0
001642bd: lea    rcx, [rip + 0x3b8b5cc]                   ; [0x3cef890] meta:GlobalVariables_TypeInfo
001642c4: call   0x182f609b0
001642c9: lea    rcx, [rip + 0x3b52e80]                   ; [0x3cb7150] meta:System.IO.Path_TypeInfo
001642d0: call   0x182f609b0
001642d5: lea    rcx, [rip + 0x3b8ab9c]                   ; [0x3ceee78] str:'.fullInstall'
001642dc: call   0x182f609b0
001642e1: mov    byte ptr [rip + 0x3da8488], 1            ; [0x3f0c770] (bss)
001642e8: mov    rcx, qword ptr [rip + 0x3b51ce9]         ; [0x3cb5fd8] meta:UnityEngine.Application_TypeInfo
001642ef: cmp    dword ptr [rcx + 0xe0], 0
001642f6: jne    0x1801642fd
001642f8: call   0x182f60cf0
001642fd: xor    ecx, ecx
001642ff: call   0x182859100                              ; UnityEngine.Application$$get_dataPath
00164304: xor    edx, edx
00164306: mov    rcx, rax
00164309: call   0x181b12690                              ; System.IO.Directory$$GetParent
0016430e: test   rax, rax
00164311: je     0x180164709
00164317: mov    r8, qword ptr [rax]
0016431a: mov    rcx, rax
0016431d: mov    rdx, qword ptr [r8 + 0x1c0]
00164324: call   qword ptr [r8 + 0x1b8]
0016432b: mov    rcx, qword ptr [rip + 0x3b52e1e]         ; [0x3cb7150] meta:System.IO.Path_TypeInfo
00164332: mov    rbx, rax
00164335: cmp    dword ptr [rcx + 0xe0], 0
0016433c: jne    0x180164343
0016433e: call   0x182f60cf0
00164343: mov    rdx, qword ptr [rip + 0x3b8ab2e]         ; [0x3ceee78] str:'.fullInstall'
0016434a: xor    r8d, r8d
0016434d: mov    rcx, rbx
00164350: call   0x181b1eee0                              ; System.IO.Path$$Combine
00164355: xor    edx, edx
00164357: mov    rcx, rax
0016435a: call   0x181b1ab40                              ; System.IO.File$$Exists
0016435f: mov    rcx, qword ptr [rip + 0x3b8b52a]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
00164366: movzx  ebx, al
00164369: cmp    dword ptr [rcx + 0xe0], 0
00164370: jne    0x18016437e
00164372: call   0x182f60cf0
00164377: mov    rcx, qword ptr [rip + 0x3b8b512]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
0016437e: mov    rcx, qword ptr [rcx + 0xb8]
00164385: xor    bl, 1
00164388: mov    byte ptr [rcx + 0x10], bl
0016438b: mov    rcx, qword ptr [rip + 0x3b2feee]         ; [0x3c94280] meta:ʵˁʼʾʽʶʵʹʴʸʻ_TypeInfo
00164392: cmp    dword ptr [rcx + 0xe0], 0
00164399: jne    0x1801643a0
0016439b: call   0x182f60cf0
