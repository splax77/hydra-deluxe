002faa40: push   rbx
002faa42: sub    rsp, 0x40
002faa46: cmp    byte ptr [rip + 0x3c1307d], 0            ; [0x3f0daca] (bss)
002faa4d: mov    rbx, rcx
002faa50: jne    0x1802faa7d
002faa52: lea    rcx, [rip + 0x39dc007]                   ; [0x3cd6a60] metamethod:Method$System.Collections.Generic.List<ʽʼˀʾʲʻˀʵʵʺˁ>.get_Count()
002faa59: call   0x182f609b0
002faa5e: lea    rcx, [rip + 0x39dc0bb]                   ; [0x3cd6b20] metamethod:Method$System.Collections.Generic.List<ʽʼˀʾʲʻˀʵʵʺˁ>.get_Item()
002faa65: call   0x182f609b0
002faa6a: lea    rcx, [rip + 0x39a7cf7]                   ; [0x3ca2768] meta:System.Math_TypeInfo
002faa71: call   0x182f609b0
002faa76: mov    byte ptr [rip + 0x3c1304d], 1            ; [0x3f0daca] (bss)
002faa7d: mov    rcx, qword ptr [rbx + 0x48]
002faa81: mov    qword ptr [rsp + 0x50], rdi
002faa86: movaps xmmword ptr [rsp + 0x30], xmm6
002faa8b: movaps xmmword ptr [rsp + 0x20], xmm7
002faa90: test   rcx, rcx
002faa93: je     0x1802fabd5
002faa99: mov    r8, qword ptr [rip + 0x39dc080]          ; [0x3cd6b20] metamethod:Method$System.Collections.Generic.List<ʽʼˀʾʲʻˀʵʵʺˁ>.get_Item()
002faaa0: xor    edx, edx
002faaa2: movss  xmm6, dword ptr [rbx + 0x40]
002faaa7: call   0x180726570                              ; System.Collections.Generic.List<object>$$System.Collections.IList.get_Item
002faaac: test   rax, rax
002faaaf: je     0x1802fabd5
002faab5: movsd  xmm0, qword ptr [rax + 0x10]
002faaba: cvtps2pd xmm1, xmm6
002faabd: movsd  xmm6, qword ptr [rip + 0x2d694eb]        ; [0x3063fb0] dbl=0.5 q=0x3fe0000000000000
002faac5: subsd  xmm0, xmm6
002faac9: comisd xmm0, xmm1
002faacd: ja     0x1802fabc0
002faad3: mov    rdx, qword ptr [rbx + 0x48]
002faad7: test   rdx, rdx
002faada: je     0x1802fabd5
002faae0: mov    edx, dword ptr [rdx + 0x18]
002faae3: mov    r8, qword ptr [rip + 0x39dc036]          ; [0x3cd6b20] metamethod:Method$System.Collections.Generic.List<ʽʼˀʾʲʻˀʵʵʺˁ>.get_Item()
002faaea: dec    edx
002faaec: mov    rcx, qword ptr [rbx + 0x48]
002faaf0: movss  xmm7, dword ptr [rbx + 0x40]
002faaf5: call   0x180726570                              ; System.Collections.Generic.List<object>$$System.Collections.IList.get_Item
002faafa: test   rax, rax
002faafd: je     0x1802fabd5
002fab03: movsd  xmm0, qword ptr [rax + 0x10]
002fab08: cvtps2pd xmm1, xmm7
002fab0b: addsd  xmm0, xmm6
002fab0f: comisd xmm1, xmm0
002fab13: ja     0x1802fabc0
002fab19: xor    edx, edx
002fab1b: mov    rcx, rbx
002fab1e: call   0x1802f9e70                              ; Calibrator$$ʵˁˀˀʵʴʿʹʳʲʾ
002fab23: mov    rdi, rax
002fab26: test   rax, rax
002fab29: je     0x1802fabd5
002fab2f: mov    rcx, qword ptr [rip + 0x39a7c32]         ; [0x3ca2768] meta:System.Math_TypeInfo
002fab36: movss  xmm6, dword ptr [rbx + 0x40]
002fab3b: movsd  xmm7, qword ptr [rax + 0x10]
002fab40: cmp    dword ptr [rcx + 0xe0], 0
002fab47: jne    0x1802fab4e
002fab49: call   0x182f60cf0
002fab4e: cmp    byte ptr [rdi + 0x20], 0
002fab52: jne    0x1802fabc0
002fab54: cvtpd2ps xmm0, xmm7
002fab58: subss  xmm6, xmm0
002fab5c: movss  xmm0, dword ptr [rip + 0x2d69258]        ; [0x3063dbc] flt=1.0 i=1065353216
002fab64: andps  xmm6, xmmword ptr [rip + 0x2d692d5]      ; [0x3063e40] xmm dbl=(nan, nan) flt=(nan, nan, nan, nan)
002fab6b: comiss xmm0, xmm6
002fab6e: jbe    0x1802fabc0
002fab70: mov    rax, qword ptr [rbx + 0x58]
002fab74: test   rax, rax
002fab77: je     0x1802fabd5
002fab79: mov    rcx, qword ptr [rax + 0x18]
002fab7d: test   rcx, rcx
002fab80: je     0x1802fabd5
002fab82: xor    edx, edx
002fab84: call   0x181f362c0                              ; Rewired.Player$$GetAnyButtonDown
002fab89: test   al, al
002fab8b: je     0x1802fabc0
002fab8d: movss  xmm0, dword ptr [rbx + 0x40]
002fab92: cvtps2pd xmm0, xmm0
002fab95: mov    byte ptr [rdi + 0x20], 1
002fab99: movsd  qword ptr [rdi + 0x18], xmm0
002fab9e: mov    rcx, qword ptr [rbx + 0x30]
002faba2: test   rcx, rcx
002faba5: je     0x1802fabd5
002faba7: movss  xmm0, dword ptr [rbx + 0x40]
002fabac: xor    r8d, r8d
002fabaf: cvtps2pd xmm0, xmm0
002fabb2: subsd  xmm0, qword ptr [rdi + 0x10]
002fabb7: cvtpd2ps xmm1, xmm0
002fabbb: call   0x1802d60f0                              ; LatencySpreadDisplay$$ʼʿˁʺʾʼʽʾʳʻˁ
002fabc0: movaps xmm7, xmmword ptr [rsp + 0x20]
002fabc5: movaps xmm6, xmmword ptr [rsp + 0x30]
002fabca: mov    rdi, qword ptr [rsp + 0x50]
002fabcf: add    rsp, 0x40
002fabd3: pop    rbx
002fabd4: ret    
002fabd5: call   0x182f60c50
002fabda: int3   
002fabdb: int3   
