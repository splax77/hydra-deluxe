00254830: mov    qword ptr [rsp + 8], rbx
00254835: mov    qword ptr [rsp + 0x10], rsi
0025483a: push   rdi
0025483b: sub    rsp, 0x20
0025483f: cmp    byte ptr [rip + 0x3cb8717], 0            ; [0x3f0cf5d] (bss)
00254846: mov    esi, edx
00254848: mov    rdi, rcx
0025484b: jne    0x180254878
0025484d: lea    rcx, [rip + 0x3a9b03c]                   ; [0x3cef890] meta:GlobalVariables_TypeInfo
00254854: call   0x182f609b0
00254859: lea    rcx, [rip + 0x3a7e3e0]                   ; [0x3cd2c40] metamethod:Method$System.Collections.Generic.List<ʹʵʽˁʼʺʷʿʷʲʻ>..ctor()
00254860: call   0x182f609b0
00254865: lea    rcx, [rip + 0x3aa0c24]                   ; [0x3cf5490] meta:System.Collections.Generic.List<ʹʵʽˁʼʺʷʿʷʲʻ>_TypeInfo
0025486c: call   0x182f609b0
00254871: mov    byte ptr [rip + 0x3cb86e5], 1            ; [0x3f0cf5d] (bss)
00254878: xor    edx, edx
0025487a: mov    rcx, rdi
0025487d: call   0x180006d60                              ; System.Configuration.ConfigurationCollectionAttribute$$.ctor
00254882: mov    dword ptr [rdi + 0x50], esi
00254885: mov    rcx, qword ptr [rip + 0x3aa0c04]         ; [0x3cf5490] meta:System.Collections.Generic.List<ʹʵʽˁʼʺʷʿʷʲʻ>_TypeInfo
0025488c: call   0x182f60c00
00254891: mov    r8, qword ptr [rip + 0x3a7e3a8]          ; [0x3cd2c40] metamethod:Method$System.Collections.Generic.List<ʹʵʽˁʼʺʷʿʷʲʻ>..ctor()
00254898: mov    edx, esi
0025489a: mov    rcx, rax
0025489d: mov    rbx, rax
002548a0: call   0x180706bc0                              ; System.Collections.Generic.List<UserDataStore_PlayerPrefs.ControllerElementByRoleMap.Entry>$$.ctor
002548a5: lea    rcx, [rdi + 0x58]
002548a9: mov    qword ptr [rdi + 0x58], rbx
002548ad: mov    rdx, rbx
002548b0: call   0x182f5fc00
002548b5: mov    rax, qword ptr [rip + 0x3a9afd4]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
002548bc: cmp    dword ptr [rax + 0xe0], 0
002548c3: jne    0x1802548d4
002548c5: mov    rcx, rax
002548c8: call   0x182f60cf0
002548cd: mov    rax, qword ptr [rip + 0x3a9afbc]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
002548d4: mov    rax, qword ptr [rax + 0xb8]
002548db: mov    rdx, qword ptr [rax + 8]
002548df: test   rdx, rdx
002548e2: je     0x180254907
002548e4: mov    rdx, qword ptr [rdx + 0xe8]
002548eb: lea    rcx, [rdi + 0x60]
002548ef: mov    qword ptr [rdi + 0x60], rdx
002548f3: mov    rbx, qword ptr [rsp + 0x30]
002548f8: mov    rsi, qword ptr [rsp + 0x38]
002548fd: add    rsp, 0x20
00254901: pop    rdi
00254902: jmp    0x182f5fc00
00254907: call   0x182f60c50
0025490c: int3   
0025490d: int3   
