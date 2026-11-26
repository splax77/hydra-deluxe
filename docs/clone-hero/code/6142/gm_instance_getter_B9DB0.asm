000b9db0: push   rbx
000b9db2: sub    rsp, 0x20
000b9db6: cmp    byte ptr [rip + 0x3e523c9], 0            ; [0x3f0c186] (bss)
000b9dbd: jne    0x1800b9dea
000b9dbf: lea    rcx, [rip + 0x3c3498a]                   ; [0x3cee750] meta:GameManager_TypeInfo
000b9dc6: call   0x182f609b0
000b9dcb: lea    rcx, [rip + 0x3bf7c76]                   ; [0x3cb1a48] metamethod:Method$UnityEngine.Object.FindObjectOfType<GameManager>()
000b9dd2: call   0x182f609b0
000b9dd7: lea    rcx, [rip + 0x3bf8e8a]                   ; [0x3cb2c68] meta:UnityEngine.Object_TypeInfo
000b9dde: call   0x182f609b0
000b9de3: mov    byte ptr [rip + 0x3e5239c], 1            ; [0x3f0c186] (bss)
000b9dea: mov    rax, qword ptr [rip + 0x3c3495f]         ; [0x3cee750] meta:GameManager_TypeInfo
000b9df1: mov    rcx, qword ptr [rax + 0xb8]
000b9df8: mov    rbx, qword ptr [rcx]
000b9dfb: mov    rcx, qword ptr [rip + 0x3bf8e66]         ; [0x3cb2c68] meta:UnityEngine.Object_TypeInfo
000b9e02: cmp    dword ptr [rcx + 0xe0], 0
000b9e09: jne    0x1800b9e10
000b9e0b: call   0x182f60cf0
000b9e10: xor    r8d, r8d
000b9e13: xor    edx, edx
000b9e15: mov    rcx, rbx
000b9e18: call   0x18287fd30                              ; UnityEngine.Object$$op_Equality
000b9e1d: test   al, al
000b9e1f: je     0x1800b9e69
000b9e21: mov    rcx, qword ptr [rip + 0x3bf8e40]         ; [0x3cb2c68] meta:UnityEngine.Object_TypeInfo
000b9e28: cmp    dword ptr [rcx + 0xe0], 0
000b9e2f: jne    0x1800b9e36
000b9e31: call   0x182f60cf0
000b9e36: mov    rcx, qword ptr [rip + 0x3bf7c0b]         ; [0x3cb1a48] metamethod:Method$UnityEngine.Object.FindObjectOfType<GameManager>()
000b9e3d: call   0x1804e6370                              ; UnityEngine.Object$$FindObjectOfType<object>
000b9e42: mov    rcx, qword ptr [rip + 0x3c34907]         ; [0x3cee750] meta:GameManager_TypeInfo
000b9e49: mov    rdx, qword ptr [rcx + 0xb8]
000b9e50: mov    qword ptr [rdx], rax
000b9e53: mov    rdx, rax
000b9e56: mov    rcx, qword ptr [rip + 0x3c348f3]         ; [0x3cee750] meta:GameManager_TypeInfo
000b9e5d: mov    rcx, qword ptr [rcx + 0xb8]
000b9e64: call   0x182f5fc00
000b9e69: mov    rax, qword ptr [rip + 0x3c348e0]         ; [0x3cee750] meta:GameManager_TypeInfo
000b9e70: mov    rax, qword ptr [rax + 0xb8]
000b9e77: mov    rax, qword ptr [rax]
000b9e7a: add    rsp, 0x20
000b9e7e: pop    rbx
000b9e7f: ret    
000b9e80: mov    qword ptr [rsp + 0x18], rbx
000b9e85: push   rdi
000b9e86: sub    rsp, 0x20
000b9e8a: cmp    byte ptr [rip + 0x3e52323], 0            ; [0x3f0c1b4] (bss)
000b9e91: mov    rdi, rcx
000b9e94: movsxd rbx, edx
000b9e97: jne    0x1800b9eb8
000b9e99: lea    rcx, [rip + 0x3c09978]                   ; [0x3cc3818] meta:CHNetManager_TypeInfo
000b9ea0: call   0x182f609b0
000b9ea5: lea    rcx, [rip + 0x3c359e4]                   ; [0x3cef890] meta:GlobalVariables_TypeInfo
