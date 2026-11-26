0039c910: mov    qword ptr [rsp + 8], rbx
0039c915: push   rdi
0039c916: sub    rsp, 0x20
0039c91a: cmp    byte ptr [rip + 0x3b719a6], 0            ; [0x3f0e2c7] (bss)
0039c921: mov    rdi, rdx
0039c924: jne    0x18039ca39
0039c92a: lea    rcx, [rip + 0x38fb9ef]                   ; [0x3c98320] meta:ʹʺʽˁʽˁˀʼʶʷʼ_TypeInfo
0039c931: call   0x182f609b0
0039c936: lea    rcx, [rip + 0x390161b]                   ; [0x3c9df58] meta:ʿʳʶʵˁʵʳʿʷʴʹ_TypeInfo
0039c93d: call   0x182f609b0
0039c942: lea    rcx, [rip + 0x3960487]                   ; [0x3cfcdd0] str:'Online Highway Placement'
0039c949: call   0x182f609b0
0039c94e: lea    rcx, [rip + 0x394545b]                   ; [0x3ce1db0] str:'Songs Per Player'
0039c955: call   0x182f609b0
0039c95a: lea    rcx, [rip + 0x391f51f]                   ; [0x3cbbe80] str:'Export Current Song'
0039c961: call   0x182f609b0
0039c966: lea    rcx, [rip + 0x391fa5b]                   ; [0x3cbc3c8] str:'Language'
0039c96d: call   0x182f609b0
0039c972: lea    rcx, [rip + 0x39055df]                   ; [0x3ca1f58] str:'Allow Clients To Remove Songs'
0039c979: call   0x182f609b0
0039c97e: lea    rcx, [rip + 0x3962bdb]                   ; [0x3cff560] str:'Open Default Songs Folder'
0039c985: call   0x182f609b0
0039c98a: lea    rcx, [rip + 0x391b7b7]                   ; [0x3cb8148] str:'Remote Player Righty Flip'
0039c991: call   0x182f609b0
0039c996: lea    rcx, [rip + 0x3915863]                   ; [0x3cb2200] str:'AutoSave Results Screenshot'
0039c99d: call   0x182f609b0
0039c9a2: lea    rcx, [rip + 0x396031f]                   ; [0x3cfccc8] str:'Hide Remote Highways'
0039c9a9: call   0x182f609b0
0039c9ae: lea    rcx, [rip + 0x3935a2b]                   ; [0x3cd23e0] str:'Maximum Speed'
0039c9b5: call   0x182f609b0
0039c9ba: lea    rcx, [rip + 0x394aa57]                   ; [0x3ce7418] str:'Virtual Controller Layout'
0039c9c1: call   0x182f609b0
0039c9c6: lea    rcx, [rip + 0x3961e13]                   ; [0x3cfe7e0] str:'Highway Placement'
0039c9cd: call   0x182f609b0
0039c9d2: lea    rcx, [rip + 0x392f817]                   ; [0x3ccc1f0] str:'Scan Songs'
0039c9d9: call   0x182f609b0
0039c9de: lea    rcx, [rip + 0x3935f7b]                   ; [0x3cd2960] str:'Server Tickrate'
0039c9e5: call   0x182f609b0
0039c9ea: lea    rcx, [rip + 0x390a257]                   ; [0x3ca6c48] str:'Analytics Privacy Dialog'
0039c9f1: call   0x182f609b0
0039c9f6: lea    rcx, [rip + 0x3900d4b]                   ; [0x3c9d748] str:'Drum Pad Scrolling'
0039c9fd: call   0x182f609b0
0039ca02: lea    rcx, [rip + 0x3939a77]                   ; [0x3cd6480] str:'Show Full Playlist'
0039ca09: call   0x182f609b0
0039ca0e: lea    rcx, [rip + 0x3962c03]                   ; [0x3cff618] str:'Open Logs Folder'
0039ca15: call   0x182f609b0
0039ca1a: lea    rcx, [rip + 0x393e757]                   ; [0x3cdb178] str:'Minimum Speed'
0039ca21: call   0x182f609b0
0039ca26: lea    rcx, [rip + 0x393a053]                   ; [0x3cd6a80] str:'Show Remote Player Names'
0039ca2d: call   0x182f609b0
0039ca32: mov    byte ptr [rip + 0x3b7188e], 1            ; [0x3f0e2c7] (bss)
0039ca39: xor    edx, edx
0039ca3b: mov    rcx, rdi
0039ca3e: xor    ebx, ebx
0039ca40: call   0x180103fe0                              ; <PrivateImplementationDetails>$$ComputeStringHash
0039ca45: cmp    eax, 0x79fc094e
0039ca4a: jbe    0x18039cce4
0039ca50: cmp    eax, 0x9a73db9b
0039ca55: jbe    0x18039cb87
0039ca5b: cmp    eax, 0xb10ef5dd
0039ca60: jbe    0x18039cb18
0039ca66: cmp    eax, 0xe849f552
0039ca6b: jne    0x18039ca8c
0039ca6d: mov    rdx, qword ptr [rip + 0x394a9a4]         ; [0x3ce7418] str:'Virtual Controller Layout'
0039ca74: xor    r8d, r8d
0039ca77: mov    rcx, rdi
0039ca7a: call   0x181981570                              ; System.String$$op_Equality
0039ca7f: mov    eax, ebx
0039ca81: mov    rbx, qword ptr [rsp + 0x30]
0039ca86: add    rsp, 0x20
0039ca8a: pop    rdi
0039ca8b: ret    
0039ca8c: cmp    eax, 0xf97bfd7d
0039ca91: jne    0x18039cad0
0039ca93: mov    rdx, qword ptr [rip + 0x39399e6]         ; [0x3cd6480] str:'Show Full Playlist'
0039ca9a: xor    r8d, r8d
0039ca9d: mov    rcx, rdi
0039caa0: call   0x181981570                              ; System.String$$op_Equality
0039caa5: test   al, al
0039caa7: je     0x18039cf4f
0039caad: mov    rax, qword ptr [rip + 0x38fb86c]         ; [0x3c98320] meta:ʹʺʽˁʽˁˀʼʶʷʼ_TypeInfo
0039cab4: mov    rcx, qword ptr [rax + 0xb8]
0039cabb: mov    rbx, qword ptr [rcx + 0x148]
0039cac2: mov    rax, rbx
0039cac5: mov    rbx, qword ptr [rsp + 0x30]
0039caca: add    rsp, 0x20
0039cace: pop    rdi
0039cacf: ret    
0039cad0: cmp    eax, 0xff39929b
0039cad5: jne    0x18039cf4f
0039cadb: mov    rdx, qword ptr [rip + 0x39601e6]         ; [0x3cfccc8] str:'Hide Remote Highways'
0039cae2: xor    r8d, r8d
0039cae5: mov    rcx, rdi
0039cae8: call   0x181981570                              ; System.String$$op_Equality
0039caed: test   al, al
0039caef: je     0x18039cf4f
0039caf5: mov    rax, qword ptr [rip + 0x38fb824]         ; [0x3c98320] meta:ʹʺʽˁʽˁˀʼʶʷʼ_TypeInfo
0039cafc: mov    rcx, qword ptr [rax + 0xb8]
0039cb03: mov    rbx, qword ptr [rcx + 0x270]
0039cb0a: mov    rax, rbx
0039cb0d: mov    rbx, qword ptr [rsp + 0x30]
0039cb12: add    rsp, 0x20
0039cb16: pop    rdi
0039cb17: ret    
0039cb18: cmp    eax, 0xa5b7176b
0039cb1d: jne    0x18039cb5c
0039cb1f: mov    rdx, qword ptr [rip + 0x391f35a]         ; [0x3cbbe80] str:'Export Current Song'
0039cb26: xor    r8d, r8d
0039cb29: mov    rcx, rdi
0039cb2c: call   0x181981570                              ; System.String$$op_Equality
0039cb31: test   al, al
0039cb33: je     0x18039cf4f
0039cb39: mov    rax, qword ptr [rip + 0x38fb7e0]         ; [0x3c98320] meta:ʹʺʽˁʽˁˀʼʶʷʼ_TypeInfo
0039cb40: mov    rcx, qword ptr [rax + 0xb8]
0039cb47: mov    rbx, qword ptr [rcx + 0xe0]
0039cb4e: mov    rax, rbx
0039cb51: mov    rbx, qword ptr [rsp + 0x30]
0039cb56: add    rsp, 0x20
0039cb5a: pop    rdi
0039cb5b: ret    
0039cb5c: cmp    eax, 0xb10ef5dd
0039cb61: jne    0x18039cf4f
0039cb67: mov    rdx, qword ptr [rip + 0x390a0da]         ; [0x3ca6c48] str:'Analytics Privacy Dialog'
0039cb6e: xor    r8d, r8d
0039cb71: mov    rcx, rdi
0039cb74: call   0x181981570                              ; System.String$$op_Equality
0039cb79: mov    rax, rbx
0039cb7c: mov    rbx, qword ptr [rsp + 0x30]
0039cb81: add    rsp, 0x20
0039cb85: pop    rdi
0039cb86: ret    
0039cb87: cmp    eax, 0x85685a43
0039cb8c: jbe    0x18039cc5f
0039cb92: cmp    eax, 0x8b3b1a6e
0039cb97: jne    0x18039cbd3
0039cb99: mov    rdx, qword ptr [rip + 0x3935840]         ; [0x3cd23e0] str:'Maximum Speed'
0039cba0: xor    r8d, r8d
0039cba3: mov    rcx, rdi
0039cba6: call   0x181981570                              ; System.String$$op_Equality
0039cbab: test   al, al
0039cbad: je     0x18039cf4f
0039cbb3: mov    rax, qword ptr [rip + 0x390139e]         ; [0x3c9df58] meta:ʿʳʶʵˁʵʳʿʷʴʹ_TypeInfo
0039cbba: mov    rcx, qword ptr [rax + 0xb8]
0039cbc1: mov    rbx, qword ptr [rcx + 0x10]
0039cbc5: mov    rax, rbx
0039cbc8: mov    rbx, qword ptr [rsp + 0x30]
0039cbcd: add    rsp, 0x20
0039cbd1: pop    rdi
0039cbd2: ret    
0039cbd3: cmp    eax, 0x92230984
0039cbd8: jne    0x18039cc17
0039cbda: mov    rdx, qword ptr [rip + 0x391b567]         ; [0x3cb8148] str:'Remote Player Righty Flip'
0039cbe1: xor    r8d, r8d
0039cbe4: mov    rcx, rdi
0039cbe7: call   0x181981570                              ; System.String$$op_Equality
0039cbec: test   al, al
0039cbee: je     0x18039cf4f
0039cbf4: mov    rax, qword ptr [rip + 0x38fb725]         ; [0x3c98320] meta:ʹʺʽˁʽˁˀʼʶʷʼ_TypeInfo
0039cbfb: mov    rcx, qword ptr [rax + 0xb8]
0039cc02: mov    rbx, qword ptr [rcx + 0x278]
0039cc09: mov    rax, rbx
0039cc0c: mov    rbx, qword ptr [rsp + 0x30]
0039cc11: add    rsp, 0x20
0039cc15: pop    rdi
0039cc16: ret    
0039cc17: cmp    eax, 0x9a73db9b
0039cc1c: jne    0x18039cf4f
0039cc22: mov    rdx, qword ptr [rip + 0x391f79f]         ; [0x3cbc3c8] str:'Language'
0039cc29: xor    r8d, r8d
0039cc2c: mov    rcx, rdi
0039cc2f: call   0x181981570                              ; System.String$$op_Equality
0039cc34: test   al, al
0039cc36: je     0x18039cf4f
0039cc3c: mov    rax, qword ptr [rip + 0x38fb6dd]         ; [0x3c98320] meta:ʹʺʽˁʽˁˀʼʶʷʼ_TypeInfo
0039cc43: mov    rcx, qword ptr [rax + 0xb8]
0039cc4a: mov    rbx, qword ptr [rcx + 0x1d8]
0039cc51: mov    rax, rbx
0039cc54: mov    rbx, qword ptr [rsp + 0x30]
0039cc59: add    rsp, 0x20
0039cc5d: pop    rdi
0039cc5e: ret    
0039cc5f: cmp    eax, 0x7ec31013
0039cc64: jne    0x18039cca0
0039cc66: mov    rdx, qword ptr [rip + 0x3961b73]         ; [0x3cfe7e0] str:'Highway Placement'
0039cc6d: xor    r8d, r8d
0039cc70: mov    rcx, rdi
0039cc73: call   0x181981570                              ; System.String$$op_Equality
0039cc78: test   al, al
0039cc7a: je     0x18039cf4f
0039cc80: mov    rax, qword ptr [rip + 0x38fb699]         ; [0x3c98320] meta:ʹʺʽˁʽˁˀʼʶʷʼ_TypeInfo
0039cc87: mov    rcx, qword ptr [rax + 0xb8]
0039cc8e: mov    rbx, qword ptr [rcx + 0x30]
0039cc92: mov    rax, rbx
0039cc95: mov    rbx, qword ptr [rsp + 0x30]
0039cc9a: add    rsp, 0x20
0039cc9e: pop    rdi
0039cc9f: ret    
0039cca0: cmp    eax, 0x85685a43
0039cca5: jne    0x18039cf4f
0039ccab: mov    rdx, qword ptr [rip + 0x39450fe]         ; [0x3ce1db0] str:'Songs Per Player'
0039ccb2: xor    r8d, r8d
0039ccb5: mov    rcx, rdi
0039ccb8: call   0x181981570                              ; System.String$$op_Equality
0039ccbd: test   al, al
0039ccbf: je     0x18039cf4f
0039ccc5: mov    rax, qword ptr [rip + 0x390128c]         ; [0x3c9df58] meta:ʿʳʶʵˁʵʳʿʷʴʹ_TypeInfo
0039cccc: mov    rcx, qword ptr [rax + 0xb8]
0039ccd3: mov    rbx, qword ptr [rcx]
0039ccd6: mov    rax, rbx
0039ccd9: mov    rbx, qword ptr [rsp + 0x30]
0039ccde: add    rsp, 0x20
0039cce2: pop    rdi
0039cce3: ret    
0039cce4: cmp    eax, 0x324a5e47
0039cce9: jbe    0x18039ce16
0039ccef: cmp    eax, 0x4d527c76
0039ccf4: jbe    0x18039cdaa
0039ccfa: cmp    eax, 0x505a412c
0039ccff: jne    0x18039cd21
0039cd01: mov    rdx, qword ptr [rip + 0x3962910]         ; [0x3cff618] str:'Open Logs Folder'
0039cd08: xor    r8d, r8d
0039cd0b: mov    rcx, rdi
0039cd0e: call   0x181981570                              ; System.String$$op_Equality
0039cd13: mov    rax, rbx
0039cd16: mov    rbx, qword ptr [rsp + 0x30]
0039cd1b: add    rsp, 0x20
0039cd1f: pop    rdi
0039cd20: ret    
0039cd21: cmp    eax, 0x7739e029
0039cd26: jne    0x18039cd62
0039cd28: mov    rdx, qword ptr [rip + 0x3935c31]         ; [0x3cd2960] str:'Server Tickrate'
0039cd2f: xor    r8d, r8d
0039cd32: mov    rcx, rdi
0039cd35: call   0x181981570                              ; System.String$$op_Equality
0039cd3a: test   al, al
0039cd3c: je     0x18039cf4f
0039cd42: mov    rax, qword ptr [rip + 0x390120f]         ; [0x3c9df58] meta:ʿʳʶʵˁʵʳʿʷʴʹ_TypeInfo
0039cd49: mov    rcx, qword ptr [rax + 0xb8]
0039cd50: mov    rbx, qword ptr [rcx + 0x20]
0039cd54: mov    rax, rbx
0039cd57: mov    rbx, qword ptr [rsp + 0x30]
0039cd5c: add    rsp, 0x20
0039cd60: pop    rdi
0039cd61: ret    
0039cd62: cmp    eax, 0x79fc094e
0039cd67: jne    0x18039cf4f
0039cd6d: mov    rdx, qword ptr [rip + 0x396005c]         ; [0x3cfcdd0] str:'Online Highway Placement'
0039cd74: xor    r8d, r8d
0039cd77: mov    rcx, rdi
0039cd7a: call   0x181981570                              ; System.String$$op_Equality
0039cd7f: test   al, al
0039cd81: je     0x18039cf4f
0039cd87: mov    rax, qword ptr [rip + 0x38fb592]         ; [0x3c98320] meta:ʹʺʽˁʽˁˀʼʶʷʼ_TypeInfo
0039cd8e: mov    rcx, qword ptr [rax + 0xb8]
0039cd95: mov    rbx, qword ptr [rcx + 0x268]
0039cd9c: mov    rax, rbx
0039cd9f: mov    rbx, qword ptr [rsp + 0x30]
0039cda4: add    rsp, 0x20
0039cda8: pop    rdi
0039cda9: ret    
0039cdaa: cmp    eax, 0x46fcb50b
0039cdaf: jne    0x18039cdeb
0039cdb1: mov    rdx, qword ptr [rip + 0x39051a0]         ; [0x3ca1f58] str:'Allow Clients To Remove Songs'
0039cdb8: xor    r8d, r8d
0039cdbb: mov    rcx, rdi
0039cdbe: call   0x181981570                              ; System.String$$op_Equality
0039cdc3: test   al, al
0039cdc5: je     0x18039cf4f
0039cdcb: mov    rax, qword ptr [rip + 0x3901186]         ; [0x3c9df58] meta:ʿʳʶʵˁʵʳʿʷʴʹ_TypeInfo
0039cdd2: mov    rcx, qword ptr [rax + 0xb8]
0039cdd9: mov    rbx, qword ptr [rcx + 8]
0039cddd: mov    rax, rbx
0039cde0: mov    rbx, qword ptr [rsp + 0x30]
0039cde5: add    rsp, 0x20
0039cde9: pop    rdi
0039cdea: ret    
0039cdeb: cmp    eax, 0x4d527c76
0039cdf0: jne    0x18039cf4f
0039cdf6: mov    rdx, qword ptr [rip + 0x392f3f3]         ; [0x3ccc1f0] str:'Scan Songs'
0039cdfd: xor    r8d, r8d
0039ce00: mov    rcx, rdi
0039ce03: call   0x181981570                              ; System.String$$op_Equality
0039ce08: mov    rax, rbx
0039ce0b: mov    rbx, qword ptr [rsp + 0x30]
0039ce10: add    rsp, 0x20
0039ce14: pop    rdi
0039ce15: ret    
0039ce16: cmp    eax, 0x2c944526
0039ce1b: jbe    0x18039ceee
0039ce21: cmp    eax, 0x2e135810
0039ce26: jne    0x18039ce62
0039ce28: mov    rdx, qword ptr [rip + 0x393e349]         ; [0x3cdb178] str:'Minimum Speed'
0039ce2f: xor    r8d, r8d
0039ce32: mov    rcx, rdi
0039ce35: call   0x181981570                              ; System.String$$op_Equality
0039ce3a: test   al, al
0039ce3c: je     0x18039cf4f
0039ce42: mov    rax, qword ptr [rip + 0x390110f]         ; [0x3c9df58] meta:ʿʳʶʵˁʵʳʿʷʴʹ_TypeInfo
0039ce49: mov    rcx, qword ptr [rax + 0xb8]
0039ce50: mov    rbx, qword ptr [rcx + 0x18]
0039ce54: mov    rax, rbx
0039ce57: mov    rbx, qword ptr [rsp + 0x30]
0039ce5c: add    rsp, 0x20
0039ce60: pop    rdi
0039ce61: ret    
0039ce62: cmp    eax, 0x31be8297
0039ce67: jne    0x18039cea6
0039ce69: mov    rdx, qword ptr [rip + 0x39008d8]         ; [0x3c9d748] str:'Drum Pad Scrolling'
0039ce70: xor    r8d, r8d
0039ce73: mov    rcx, rdi
0039ce76: call   0x181981570                              ; System.String$$op_Equality
0039ce7b: test   al, al
0039ce7d: je     0x18039cf4f
0039ce83: mov    rax, qword ptr [rip + 0x38fb496]         ; [0x3c98320] meta:ʹʺʽˁʽˁˀʼʶʷʼ_TypeInfo
0039ce8a: mov    rcx, qword ptr [rax + 0xb8]
0039ce91: mov    rbx, qword ptr [rcx + 0x140]
0039ce98: mov    rax, rbx
0039ce9b: mov    rbx, qword ptr [rsp + 0x30]
0039cea0: add    rsp, 0x20
0039cea4: pop    rdi
0039cea5: ret    
0039cea6: cmp    eax, 0x324a5e47
0039ceab: jne    0x18039cf4f
0039ceb1: mov    rdx, qword ptr [rip + 0x3939bc8]         ; [0x3cd6a80] str:'Show Remote Player Names'
0039ceb8: xor    r8d, r8d
0039cebb: mov    rcx, rdi
0039cebe: call   0x181981570                              ; System.String$$op_Equality
0039cec3: test   al, al
0039cec5: je     0x18039cf4f
0039cecb: mov    rax, qword ptr [rip + 0x38fb44e]         ; [0x3c98320] meta:ʹʺʽˁʽˁˀʼʶʷʼ_TypeInfo
0039ced2: mov    rcx, qword ptr [rax + 0xb8]
0039ced9: mov    rbx, qword ptr [rcx + 0x260]
0039cee0: mov    rax, rbx
0039cee3: mov    rbx, qword ptr [rsp + 0x30]
0039cee8: add    rsp, 0x20
0039ceec: pop    rdi
0039ceed: ret    
0039ceee: cmp    eax, 0x84f974f
0039cef3: jne    0x18039cf2e
0039cef5: mov    rdx, qword ptr [rip + 0x3915304]         ; [0x3cb2200] str:'AutoSave Results Screenshot'
0039cefc: xor    r8d, r8d
0039ceff: mov    rcx, rdi
0039cf02: call   0x181981570                              ; System.String$$op_Equality
0039cf07: test   al, al
0039cf09: je     0x18039cf4f
0039cf0b: mov    rax, qword ptr [rip + 0x38fb40e]         ; [0x3c98320] meta:ʹʺʽˁʽˁˀʼʶʷʼ_TypeInfo
0039cf12: mov    rcx, qword ptr [rax + 0xb8]
0039cf19: mov    rbx, qword ptr [rcx + 0x130]
0039cf20: mov    rax, rbx
0039cf23: mov    rbx, qword ptr [rsp + 0x30]
0039cf28: add    rsp, 0x20
0039cf2c: pop    rdi
0039cf2d: ret    
0039cf2e: cmp    eax, 0x2c944526
0039cf33: jne    0x18039cf4f
0039cf35: mov    rdx, qword ptr [rip + 0x3962624]         ; [0x3cff560] str:'Open Default Songs Folder'
0039cf3c: xor    r8d, r8d
0039cf3f: mov    rcx, rdi
0039cf42: call   0x181981570                              ; System.String$$op_Equality
0039cf47: xor    ecx, ecx
0039cf49: test   al, al
0039cf4b: cmovne rbx, rcx
0039cf4f: mov    rax, rbx
0039cf52: mov    rbx, qword ptr [rsp + 0x30]
0039cf57: add    rsp, 0x20
0039cf5b: pop    rdi
0039cf5c: ret    
0039cf5d: int3   
