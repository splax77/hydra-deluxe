0214de80: mov    qword ptr [rsp + 8], rbx
0214de85: push   rdi
0214de86: sub    rsp, 0x20
0214de8a: cmp    byte ptr [rip + 0x1dcb7b2], 0            ; [0x3f19643] (bss)
0214de91: movzx  edi, dl
0214de94: mov    ebx, ecx
0214de96: jne    0x18214dff3
0214de9c: lea    rcx, [rip + 0x1b8f78d]                   ; [0x3cdd630] str:'ModChart Prep'
0214dea3: call   0x182f609b0
0214dea8: lea    rcx, [rip + 0x1b58951]                   ; [0x3ca6800] str:'Precision Mode'
0214deaf: call   0x182f609b0
0214deb4: lea    rcx, [rip + 0x1b53afd]                   ; [0x3ca19b8] str:'All Opens'
0214debb: call   0x182f609b0
0214dec0: lea    rcx, [rip + 0x1b8f6a9]                   ; [0x3cdd570] str:'ModChart Lite'
0214dec7: call   0x182f609b0
0214decc: lea    rcx, [rip + 0x1b87e65]                   ; [0x3cd5d38] str:'Gamepad Mode'
0214ded3: call   0x182f609b0
0214ded8: lea    rcx, [rip + 0x1ba59e1]                   ; [0x3cf38c0] str:'Note Shuffle'
0214dedf: call   0x182f609b0
0214dee4: lea    rcx, [rip + 0x1baf9dd]                   ; [0x3cfd8c8] str:'2x Kick'
0214deeb: call   0x182f609b0
0214def0: lea    rcx, [rip + 0x1b78849]                   ; [0x3cc6740] str:'Brutal Mode'
0214def7: call   0x182f609b0
0214defc: lea    rcx, [rip + 0x1b537e5]                   ; [0x3ca16e8] str:'All HOPOs'
0214df03: call   0x182f609b0
0214df08: lea    rcx, [rip + 0x1b9b871]                   ; [0x3ce9780] str:'No Kick'
0214df0f: call   0x182f609b0
0214df14: lea    rcx, [rip + 0x1b53b4d]                   ; [0x3ca1a68] str:'All Strums'
0214df1b: call   0x182f609b0
0214df20: lea    rcx, [rip + 0x1b4f6b9]                   ; [0x3c9d5e0] str:'Dropless Sustains'
0214df27: call   0x182f609b0
0214df2c: lea    rcx, [rip + 0x1b851ed]                   ; [0x3cd3120] str:'Unknown'
0214df33: call   0x182f609b0
0214df38: lea    rcx, [rip + 0x1b4e729]                   ; [0x3c9c668] str:'Double Notes'
0214df3f: call   0x182f609b0
0214df44: lea    rcx, [rip + 0x1b8f565]                   ; [0x3cdd4b0] str:'ModChart Full'
0214df4b: call   0x182f609b0
0214df50: lea    rcx, [rip + 0x1b45719]                   ; [0x3c93670] str:'Deadly Ghosting'
0214df57: call   0x182f609b0
0214df5c: lea    rcx, [rip + 0x1b8d755]                   ; [0x3cdb6b8] str:'Mirror Mode'
0214df63: call   0x182f609b0
0214df68: lea    rcx, [rip + 0x1b9b511]                   ; [0x3ce9480] str:'No Ghosting'
0214df6f: call   0x182f609b0
0214df74: lea    rcx, [rip + 0x1b9fafd]                   ; [0x3ceda78] str:'Classic Gamepad'
0214df7b: call   0x182f609b0
0214df80: lea    rcx, [rip + 0x1b53811]                   ; [0x3ca1798] str:'All Kicks'
0214df87: call   0x182f609b0
0214df8c: lea    rcx, [rip + 0x1b63ed5]                   ; [0x3cb1e68] str:'Auto Strum'
0214df93: call   0x182f609b0
0214df98: lea    rcx, [rip + 0x1b9bae1]                   ; [0x3ce9a80] str:'No Modifiers'
0214df9f: call   0x182f609b0
0214dfa4: lea    rcx, [rip + 0x1b73b9d]                   ; [0x3cc1b48] str:'Lights Out'
0214dfab: call   0x182f609b0
0214dfb0: lea    rcx, [rip + 0x1b559c1]                   ; [0x3ca3978] str:'Drunk Mode'
0214dfb7: call   0x182f609b0
0214dfbc: lea    rcx, [rip + 0x1ba6cf5]                   ; [0x3cf4cb8] str:'HOPOs To Taps'
0214dfc3: call   0x182f609b0
0214dfc8: lea    rcx, [rip + 0x1b455e1]                   ; [0x3c935b0] str:'Deadly Dynamics'
0214dfcf: call   0x182f609b0
0214dfd4: lea    rcx, [rip + 0x1b53b45]                   ; [0x3ca1b20] str:'All Taps'
0214dfdb: call   0x182f609b0
0214dfe0: lea    rcx, [rip + 0x1ba7599]                   ; [0x3cf5580] str:'Strumless HOPOs'
0214dfe7: call   0x182f609b0
0214dfec: mov    byte ptr [rip + 0x1dcb650], 1            ; [0x3f19643] (bss)
0214dff3: cmp    dil, 6
0214dff7: je     0x18214dfff
0214dff9: cmp    dil, 9
0214dffd: jne    0x18214e036
0214dfff: cmp    ebx, 4
0214e002: jle    0x18214e271
0214e008: cmp    ebx, 8
0214e00b: jne    0x18214e01f
0214e00d: mov    rax, qword ptr [rip + 0x1b53784]         ; [0x3ca1798] str:'All Kicks'
0214e014: mov    rbx, qword ptr [rsp + 0x30]
0214e019: add    rsp, 0x20
0214e01d: pop    rdi
0214e01e: ret    
0214e01f: cmp    ebx, 0x10
0214e022: jne    0x18214e036
0214e024: mov    rax, qword ptr [rip + 0x1b45585]         ; [0x3c935b0] str:'Deadly Dynamics'
0214e02b: mov    rbx, qword ptr [rsp + 0x30]
0214e030: add    rsp, 0x20
0214e034: pop    rdi
0214e035: ret    
0214e036: cmp    ebx, 0x800
0214e03c: jle    0x18214e18c
0214e042: cmp    ebx, 0x10000
0214e048: jle    0x18214e0fa
0214e04e: cmp    ebx, 0x80000
0214e054: jle    0x18214e0a8
0214e056: cmp    ebx, 0x100000
0214e05c: jne    0x18214e070
0214e05e: mov    rax, qword ptr [rip + 0x1b87cd3]         ; [0x3cd5d38] str:'Gamepad Mode'
0214e065: mov    rbx, qword ptr [rsp + 0x30]
0214e06a: add    rsp, 0x20
0214e06e: pop    rdi
0214e06f: ret    
0214e070: cmp    ebx, 0x200000
0214e076: jne    0x18214e08a
0214e078: mov    rax, qword ptr [rip + 0x1b9f9f9]         ; [0x3ceda78] str:'Classic Gamepad'
0214e07f: mov    rbx, qword ptr [rsp + 0x30]
0214e084: add    rsp, 0x20
0214e088: pop    rdi
0214e089: ret    
0214e08a: cmp    ebx, 0x400000
0214e090: jne    0x18214e2de
0214e096: mov    rax, qword ptr [rip + 0x1b455d3]         ; [0x3c93670] str:'Deadly Ghosting'
0214e09d: mov    rbx, qword ptr [rsp + 0x30]
0214e0a2: add    rsp, 0x20
0214e0a6: pop    rdi
0214e0a7: ret    
0214e0a8: cmp    ebx, 0x20000
0214e0ae: jne    0x18214e0c2
0214e0b0: mov    rax, qword ptr [rip + 0x1ba74c9]         ; [0x3cf5580] str:'Strumless HOPOs'
0214e0b7: mov    rbx, qword ptr [rsp + 0x30]
0214e0bc: add    rsp, 0x20
0214e0c0: pop    rdi
0214e0c1: ret    
0214e0c2: cmp    ebx, 0x40000
0214e0c8: jne    0x18214e0dc
0214e0ca: mov    rax, qword ptr [rip + 0x1b4e597]         ; [0x3c9c668] str:'Double Notes'
0214e0d1: mov    rbx, qword ptr [rsp + 0x30]
0214e0d6: add    rsp, 0x20
0214e0da: pop    rdi
0214e0db: ret    
0214e0dc: cmp    ebx, 0x80000
0214e0e2: jne    0x18214e2de
0214e0e8: mov    rax, qword ptr [rip + 0x1b9b391]         ; [0x3ce9480] str:'No Ghosting'
0214e0ef: mov    rbx, qword ptr [rsp + 0x30]
0214e0f4: add    rsp, 0x20
0214e0f8: pop    rdi
0214e0f9: ret    
0214e0fa: cmp    ebx, 0x2000
0214e100: jle    0x18214e154
0214e102: cmp    ebx, 0x4000
0214e108: jne    0x18214e11c
0214e10a: mov    rax, qword ptr [rip + 0x1b63d57]         ; [0x3cb1e68] str:'Auto Strum'
0214e111: mov    rbx, qword ptr [rsp + 0x30]
0214e116: add    rsp, 0x20
0214e11a: pop    rdi
0214e11b: ret    
0214e11c: cmp    ebx, 0x8000
0214e122: jne    0x18214e136
0214e124: mov    rax, qword ptr [rip + 0x1b78615]         ; [0x3cc6740] str:'Brutal Mode'
0214e12b: mov    rbx, qword ptr [rsp + 0x30]
0214e130: add    rsp, 0x20
0214e134: pop    rdi
0214e135: ret    
0214e136: cmp    ebx, 0x10000
0214e13c: jne    0x18214e2de
0214e142: mov    rax, qword ptr [rip + 0x1b4f497]         ; [0x3c9d5e0] str:'Dropless Sustains'
0214e149: mov    rbx, qword ptr [rsp + 0x30]
0214e14e: add    rsp, 0x20
0214e152: pop    rdi
0214e153: ret    
0214e154: cmp    ebx, 0x1000
0214e15a: jne    0x18214e16e
0214e15c: mov    rax, qword ptr [rip + 0x1b5869d]         ; [0x3ca6800] str:'Precision Mode'
0214e163: mov    rbx, qword ptr [rsp + 0x30]
0214e168: add    rsp, 0x20
0214e16c: pop    rdi
0214e16d: ret    
0214e16e: cmp    ebx, 0x2000
0214e174: jne    0x18214e2de
0214e17a: mov    rax, qword ptr [rip + 0x1b557f7]         ; [0x3ca3978] str:'Drunk Mode'
0214e181: mov    rbx, qword ptr [rsp + 0x30]
0214e186: add    rsp, 0x20
0214e18a: pop    rdi
0214e18b: ret    
0214e18c: cmp    ebx, 0x40
0214e18f: jle    0x18214e227
0214e195: cmp    ebx, 0x100
0214e19b: jle    0x18214e1ef
0214e19d: cmp    ebx, 0x200
0214e1a3: jne    0x18214e1b7
0214e1a5: mov    rax, qword ptr [rip + 0x1b8f304]         ; [0x3cdd4b0] str:'ModChart Full'
0214e1ac: mov    rbx, qword ptr [rsp + 0x30]
0214e1b1: add    rsp, 0x20
0214e1b5: pop    rdi
0214e1b6: ret    
0214e1b7: cmp    ebx, 0x400
0214e1bd: jne    0x18214e1d1
0214e1bf: mov    rax, qword ptr [rip + 0x1b8f3aa]         ; [0x3cdd570] str:'ModChart Lite'
0214e1c6: mov    rbx, qword ptr [rsp + 0x30]
0214e1cb: add    rsp, 0x20
0214e1cf: pop    rdi
0214e1d0: ret    
0214e1d1: cmp    ebx, 0x800
0214e1d7: jne    0x18214e2de
0214e1dd: mov    rax, qword ptr [rip + 0x1b8f44c]         ; [0x3cdd630] str:'ModChart Prep'
0214e1e4: mov    rbx, qword ptr [rsp + 0x30]
0214e1e9: add    rsp, 0x20
0214e1ed: pop    rdi
0214e1ee: ret    
0214e1ef: cmp    ebx, 0x80
0214e1f5: jne    0x18214e209
0214e1f7: mov    rax, qword ptr [rip + 0x1ba6aba]         ; [0x3cf4cb8] str:'HOPOs To Taps'
0214e1fe: mov    rbx, qword ptr [rsp + 0x30]
0214e203: add    rsp, 0x20
0214e207: pop    rdi
0214e208: ret    
0214e209: cmp    ebx, 0x100
0214e20f: jne    0x18214e2de
0214e215: mov    rax, qword ptr [rip + 0x1b7392c]         ; [0x3cc1b48] str:'Lights Out'
0214e21c: mov    rbx, qword ptr [rsp + 0x30]
0214e221: add    rsp, 0x20
0214e225: pop    rdi
0214e226: ret    
0214e227: cmp    ebx, 8
0214e22a: jle    0x18214e29f
0214e22c: cmp    ebx, 0x10
0214e22f: jne    0x18214e243
0214e231: mov    rax, qword ptr [rip + 0x1b53780]         ; [0x3ca19b8] str:'All Opens'
0214e238: mov    rbx, qword ptr [rsp + 0x30]
0214e23d: add    rsp, 0x20
0214e241: pop    rdi
0214e242: ret    
0214e243: cmp    ebx, 0x20
0214e246: jne    0x18214e25a
0214e248: mov    rax, qword ptr [rip + 0x1b8d469]         ; [0x3cdb6b8] str:'Mirror Mode'
0214e24f: mov    rbx, qword ptr [rsp + 0x30]
0214e254: add    rsp, 0x20
0214e258: pop    rdi
0214e259: ret    
0214e25a: cmp    ebx, 0x40
0214e25d: jne    0x18214e2de
0214e25f: mov    rax, qword ptr [rip + 0x1ba565a]         ; [0x3cf38c0] str:'Note Shuffle'
0214e266: mov    rbx, qword ptr [rsp + 0x30]
0214e26b: add    rsp, 0x20
0214e26f: pop    rdi
0214e270: ret    
0214e271: cmp    ebx, 2
0214e274: jne    0x18214e288
0214e276: mov    rax, qword ptr [rip + 0x1baf64b]         ; [0x3cfd8c8] str:'2x Kick'
0214e27d: mov    rbx, qword ptr [rsp + 0x30]
0214e282: add    rsp, 0x20
0214e286: pop    rdi
0214e287: ret    
0214e288: cmp    ebx, 4
0214e28b: jne    0x18214e29f
0214e28d: mov    rax, qword ptr [rip + 0x1b9b4ec]         ; [0x3ce9780] str:'No Kick'
0214e294: mov    rbx, qword ptr [rsp + 0x30]
0214e299: add    rsp, 0x20
0214e29d: pop    rdi
0214e29e: ret    
0214e29f: lea    ecx, [rbx - 1]
0214e2a2: test   ecx, ecx
0214e2a4: je     0x18214e302
0214e2a6: sub    ecx, 1
0214e2a9: je     0x18214e2f0
0214e2ab: sub    ecx, 1
0214e2ae: je     0x18214e2de
0214e2b0: cmp    ecx, 1
0214e2b3: je     0x18214e2cc
0214e2b5: cmp    ebx, 8
0214e2b8: jne    0x18214e2de
0214e2ba: mov    rax, qword ptr [rip + 0x1b5385f]         ; [0x3ca1b20] str:'All Taps'
0214e2c1: mov    rbx, qword ptr [rsp + 0x30]
0214e2c6: add    rsp, 0x20
0214e2ca: pop    rdi
0214e2cb: ret    
0214e2cc: mov    rax, qword ptr [rip + 0x1b53415]         ; [0x3ca16e8] str:'All HOPOs'
0214e2d3: mov    rbx, qword ptr [rsp + 0x30]
0214e2d8: add    rsp, 0x20
0214e2dc: pop    rdi
0214e2dd: ret    
0214e2de: mov    rax, qword ptr [rip + 0x1b84e3b]         ; [0x3cd3120] str:'Unknown'
0214e2e5: mov    rbx, qword ptr [rsp + 0x30]
0214e2ea: add    rsp, 0x20
0214e2ee: pop    rdi
0214e2ef: ret    
0214e2f0: mov    rax, qword ptr [rip + 0x1b53771]         ; [0x3ca1a68] str:'All Strums'
0214e2f7: mov    rbx, qword ptr [rsp + 0x30]
0214e2fc: add    rsp, 0x20
0214e300: pop    rdi
0214e301: ret    
0214e302: mov    rax, qword ptr [rip + 0x1b9b777]         ; [0x3ce9a80] str:'No Modifiers'
0214e309: mov    rbx, qword ptr [rsp + 0x30]
0214e30e: add    rsp, 0x20
0214e312: pop    rdi
0214e313: ret    
0214e314: int3   
