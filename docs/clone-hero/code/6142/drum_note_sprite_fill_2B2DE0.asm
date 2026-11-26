002b2de0: push   rbp
002b2de2: push   rbx
002b2de3: push   rsi
002b2de4: push   r12
002b2de6: push   r15
002b2de8: mov    rbp, rsp
002b2deb: sub    rsp, 0x50
002b2def: cmp    byte ptr [rip + 0x3c5aa30], 0            ; [0x3f0d826] (bss)
002b2df6: mov    r12, r9
002b2df9: movsxd r15, r8d
002b2dfc: mov    rsi, rdx
002b2dff: mov    rbx, rcx
002b2e02: jne    0x1802b2e17
002b2e04: lea    rcx, [rip + 0x39fd1cd]                   ; [0x3caffd8] meta:NoteAnimator_TypeInfo
002b2e0b: call   0x182f609b0
002b2e10: mov    byte ptr [rip + 0x3c5aa0f], 1            ; [0x3f0d826] (bss)
002b2e17: mov    qword ptr [rsp + 0x80], rdi
002b2e1f: mov    qword ptr [rsp + 0x90], r13
002b2e27: mov    qword ptr [rsp + 0x98], r14
002b2e2f: test   rsi, rsi
002b2e32: je     0x1802b38b4
002b2e38: movzx  eax, byte ptr [rsi + 0x21]
002b2e3c: movzx  r13d, byte ptr [rsi + 0x20]
002b2e41: mov    r14, qword ptr [rsi + 0x18]
002b2e45: movzx  edi, byte ptr [rsi + 0x22]
002b2e49: mov    byte ptr [rbp + 0x38], al
002b2e4c: mov    dword ptr [rbx + 0x34], 0xfdfffe00
002b2e53: test   r12, r12
002b2e56: je     0x1802b38b4
002b2e5c: xor    edx, edx
002b2e5e: mov    rcx, r12
002b2e61: call   0x18214b5e0                              ; ʽʿʸʸʾʶʶʾʶʹʲ$$ʲʾʴʴˀʷˀʶʴʼʻ
002b2e66: test   al, al
002b2e68: jne    0x1802b30bb
002b2e6e: xor    edx, edx
002b2e70: mov    rcx, r12
002b2e73: call   0x18214be20                              ; ʽʿʸʸʾʶʶʾʶʹʲ$$ˁʶˀʼʼʾʿʽʺʻʵ
002b2e78: test   al, al
002b2e7a: jne    0x1802b2f3e
002b2e80: test   r13b, r13b
002b2e83: jne    0x1802b2e93
002b2e85: xor    edx, edx
002b2e87: mov    rcx, r12
002b2e8a: call   0x18214b6c0                              ; ʽʿʸʸʾʶʶʾʶʹʲ$$ʵʶʲʵʹʸʺʼʶʵʷ
002b2e8f: test   al, al
002b2e91: jne    0x1802b2ef4
002b2e93: mov    rdx, qword ptr [rsi + 0xb0]
002b2e9a: mov    rcx, rbx
002b2e9d: mov    qword ptr [rbx], rdx
002b2ea0: call   0x182f5fc00
002b2ea5: mov    rdx, qword ptr [rsi + 0xb8]
002b2eac: lea    rcx, [rbx + 8]
002b2eb0: mov    qword ptr [rbx + 8], rdx
002b2eb4: call   0x182f5fc00
002b2eb9: mov    rdx, qword ptr [rsi + 0xd8]
002b2ec0: test   rdx, rdx
002b2ec3: je     0x1802b38b4
002b2ec9: mov    rax, qword ptr [rip + 0x39fd108]         ; [0x3caffd8] meta:NoteAnimator_TypeInfo
002b2ed0: mov    rcx, qword ptr [rax + 0xb8]
002b2ed7: movsxd rax, dword ptr [rcx + 8]
002b2edb: cmp    eax, dword ptr [rdx + 0x18]
002b2ede: jae    0x1802b38ba
002b2ee4: mov    rdx, qword ptr [rdx + rax*8 + 0x20]
002b2ee9: mov    eax, 0x10
002b2eee: mov    qword ptr [rbx + 0x10], rdx
002b2ef2: jmp    0x1802b2f16
002b2ef4: mov    rdx, qword ptr [rsi + 0xc8]
002b2efb: mov    rcx, rbx
002b2efe: mov    qword ptr [rbx], rdx
002b2f01: call   0x182f5fc00
002b2f06: mov    rdx, qword ptr [rsi + 0xc0]
002b2f0d: mov    eax, 8
002b2f12: mov    qword ptr [rbx + 8], rdx
002b2f16: lea    rcx, [rax + rbx]
002b2f1a: call   0x182f5fc00
002b2f1f: movdqa xmm0, xmmword ptr [rip + 0x2db0f99]      ; [0x3063ec0] xmm dbl=(0.007812501848093234, 0.007812501848093234) flt=(1.0, 1.0, 1.0, 1.0)
002b2f27: lea    rcx, [rbp - 0x30]
002b2f2b: xor    edx, edx
002b2f2d: movaps xmmword ptr [rbp - 0x30], xmm0
002b2f31: call   0x1801f2960                              ; UnityEngine.Color32$$op_Implicit
002b2f36: mov    dword ptr [rbx + 0x2c], eax
002b2f39: jmp    0x1802b2ff6
002b2f3e: mov    byte ptr [rbx + 0x37], 1
002b2f42: lea    rcx, [rbx + 8]
002b2f46: mov    rdx, qword ptr [rsi + 0xb8]
002b2f4d: mov    qword ptr [rbx + 8], rdx
002b2f51: call   0x182f5fc00
002b2f56: mov    rdx, qword ptr [rsi + 0xb0]
002b2f5d: mov    rcx, rbx
002b2f60: mov    qword ptr [rbx], rdx
002b2f63: call   0x182f5fc00
002b2f68: mov    rdx, qword ptr [rsi + 0xd0]
002b2f6f: test   rdx, rdx
002b2f72: je     0x1802b38b4
002b2f78: mov    rax, qword ptr [rip + 0x39fd059]         ; [0x3caffd8] meta:NoteAnimator_TypeInfo
002b2f7f: mov    rcx, qword ptr [rax + 0xb8]
002b2f86: movsxd rax, dword ptr [rcx + 8]
002b2f8a: cmp    eax, dword ptr [rdx + 0x18]
002b2f8d: jae    0x1802b38ba
002b2f93: mov    rdx, qword ptr [rdx + rax*8 + 0x20]
002b2f98: lea    rcx, [rbx + 0x18]
002b2f9c: mov    qword ptr [rbx + 0x18], rdx
002b2fa0: call   0x182f5fc00
002b2fa5: test   r14, r14
002b2fa8: je     0x1802b38b4
002b2fae: cmp    byte ptr [rbp + 0x50], 0
002b2fb2: jne    0x1802b2fe2
002b2fb4: mov    eax, dword ptr [r14 + 0x28c]
002b2fbb: mov    dword ptr [rbx + 0x2c], eax
002b2fbe: mov    rcx, qword ptr [r14 + 0x228]
002b2fc5: test   rcx, rcx
002b2fc8: je     0x1802b38b4
002b2fce: cmp    r15d, dword ptr [rcx + 0x18]
002b2fd2: jae    0x1802b38ba
002b2fd8: mov    ecx, dword ptr [rcx + r15*4 + 0x20]
002b2fdd: mov    dword ptr [rbx + 0x24], ecx
002b2fe0: jmp    0x1802b2ff6
002b2fe2: mov    eax, dword ptr [r14 + 0x288]
002b2fe9: mov    dword ptr [rbx + 0x2c], eax
002b2fec: mov    eax, dword ptr [r14 + 0x218]
002b2ff3: mov    dword ptr [rbx + 0x24], eax
002b2ff6: test   r13b, r13b
002b2ff9: jne    0x1802b304a
002b2ffb: xor    edx, edx
002b2ffd: mov    rcx, r12
002b3000: call   0x18214be10                              ; ʽʿʸʸʾʶʶʾʶʹʲ$$ˁʴˀʽʳʴʹʻʾʴʵ
002b3005: test   al, al
002b3007: je     0x1802b304a
002b3009: mov    rdx, qword ptr [rsi + 0xe0]
002b3010: test   rdx, rdx
002b3013: je     0x1802b38b4
002b3019: mov    rax, qword ptr [rip + 0x39fcfb8]         ; [0x3caffd8] meta:NoteAnimator_TypeInfo
002b3020: mov    rcx, qword ptr [rax + 0xb8]
002b3027: movsxd rax, dword ptr [rcx + 8]
002b302b: cmp    eax, dword ptr [rdx + 0x18]
002b302e: jae    0x1802b38ba
002b3034: mov    rdx, qword ptr [rdx + rax*8 + 0x20]
002b3039: lea    rcx, [rbx + 0x18]
002b303d: mov    qword ptr [rbx + 0x18], rdx
002b3041: call   0x182f5fc00
002b3046: mov    byte ptr [rbx + 0x37], 1
002b304a: test   r14, r14
002b304d: je     0x1802b38b4
002b3053: cmp    byte ptr [rbp + 0x50], 0
002b3057: jne    0x1802b30a2
002b3059: mov    rcx, qword ptr [r14 + 0x228]
002b3060: test   rcx, rcx
002b3063: je     0x1802b38b4
002b3069: cmp    r15d, dword ptr [rcx + 0x18]
002b306d: jae    0x1802b38ba
002b3073: mov    ecx, dword ptr [rcx + r15*4 + 0x20]
002b3078: mov    dword ptr [rbx + 0x24], ecx
002b307b: mov    rcx, qword ptr [r14 + 0x298]
002b3082: test   rcx, rcx
002b3085: je     0x1802b38b4
002b308b: cmp    r15d, dword ptr [rcx + 0x18]
002b308f: jae    0x1802b38ba
002b3095: mov    ecx, dword ptr [rcx + r15*4 + 0x20]
002b309a: mov    dword ptr [rbx + 0x28], ecx
002b309d: jmp    0x1802b350a
002b30a2: mov    eax, dword ptr [r14 + 0x220]
002b30a9: mov    dword ptr [rbx + 0x24], eax
002b30ac: mov    eax, dword ptr [r14 + 0x290]
002b30b3: mov    dword ptr [rbx + 0x28], eax
002b30b6: jmp    0x1802b350a
002b30bb: cmp    byte ptr [rbp + 0x38], 0
002b30bf: jne    0x1802b338f
002b30c5: xor    edx, edx
002b30c7: mov    rcx, r12
002b30ca: call   0x18214be20                              ; ʽʿʸʸʾʶʶʾʶʹʲ$$ˁʶˀʼʼʾʿʽʺʻʵ
002b30cf: test   al, al
002b30d1: jne    0x1802b3242
002b30d7: test   r13b, r13b
002b30da: jne    0x1802b30ea
002b30dc: xor    edx, edx
002b30de: mov    rcx, r12
002b30e1: call   0x18214b6c0                              ; ʽʿʸʸʾʶʶʾʶʹʲ$$ʵʶʲʵʹʸʺʼʶʵʷ
002b30e6: test   al, al
002b30e8: jne    0x1802b314b
002b30ea: mov    rdx, qword ptr [rsi + 0x38]
002b30ee: lea    rcx, [rbx + 8]
002b30f2: mov    qword ptr [rbx + 8], rdx
002b30f6: call   0x182f5fc00
002b30fb: mov    rdx, qword ptr [rsi + 0x60]
002b30ff: test   rdx, rdx
002b3102: je     0x1802b38b4
002b3108: mov    rax, qword ptr [rip + 0x39fcec9]         ; [0x3caffd8] meta:NoteAnimator_TypeInfo
002b310f: mov    rcx, qword ptr [rax + 0xb8]
002b3116: movsxd rax, dword ptr [rcx + 8]
002b311a: cmp    eax, dword ptr [rdx + 0x18]
002b311d: jae    0x1802b38ba
002b3123: mov    rdx, qword ptr [rdx + rax*8 + 0x20]
002b3128: lea    rcx, [rbx + 0x10]
002b312c: mov    qword ptr [rbx + 0x10], rdx
002b3130: call   0x182f5fc00
002b3135: mov    rdx, qword ptr [rsi + 0x30]
002b3139: mov    rcx, rbx
002b313c: mov    qword ptr [rbx], rdx
002b313f: call   0x182f5fc00
002b3144: test   r13b, r13b
002b3147: jne    0x1802b31b7
002b3149: jmp    0x1802b316b
002b314b: mov    rdx, qword ptr [rsi + 0x40]
002b314f: lea    rcx, [rbx + 8]
002b3153: mov    qword ptr [rbx + 8], rdx
002b3157: call   0x182f5fc00
002b315c: mov    rdx, qword ptr [rsi + 0x78]
002b3160: mov    rcx, rbx
002b3163: mov    qword ptr [rbx], rdx
002b3166: call   0x182f5fc00
002b316b: xor    edx, edx
002b316d: mov    rcx, r12
002b3170: call   0x18214be10                              ; ʽʿʸʸʾʶʶʾʶʹʲ$$ˁʴˀʽʳʴʹʻʾʴʵ
002b3175: test   al, al
002b3177: je     0x1802b31b7
002b3179: mov    rdx, qword ptr [rsi + 0x68]
002b317d: test   rdx, rdx
002b3180: je     0x1802b38b4
002b3186: mov    rax, qword ptr [rip + 0x39fce4b]         ; [0x3caffd8] meta:NoteAnimator_TypeInfo
002b318d: mov    rcx, qword ptr [rax + 0xb8]
002b3194: movsxd rax, dword ptr [rcx + 8]
002b3198: cmp    eax, dword ptr [rdx + 0x18]
002b319b: jae    0x1802b38ba
002b31a1: mov    rdx, qword ptr [rdx + rax*8 + 0x20]
002b31a6: lea    rcx, [rbx + 0x18]
002b31aa: mov    qword ptr [rbx + 0x18], rdx
002b31ae: call   0x182f5fc00
002b31b3: mov    byte ptr [rbx + 0x37], 1
002b31b7: movdqa xmm0, xmmword ptr [rip + 0x2db0d01]      ; [0x3063ec0] xmm dbl=(0.007812501848093234, 0.007812501848093234) flt=(1.0, 1.0, 1.0, 1.0)
002b31bf: lea    rcx, [rbp - 0x30]
002b31c3: xor    edx, edx
002b31c5: movaps xmmword ptr [rbp - 0x30], xmm0
002b31c9: call   0x1801f2960                              ; UnityEngine.Color32$$op_Implicit
002b31ce: mov    dword ptr [rbx + 0x2c], eax
002b31d1: test   r14, r14
002b31d4: je     0x1802b38b4
002b31da: cmp    byte ptr [rbp + 0x50], 0
002b31de: jne    0x1802b3229
002b31e0: mov    rcx, qword ptr [r14 + 0x200]
002b31e7: test   rcx, rcx
002b31ea: je     0x1802b38b4
002b31f0: cmp    r15d, dword ptr [rcx + 0x18]
002b31f4: jae    0x1802b38ba
002b31fa: mov    ecx, dword ptr [rcx + r15*4 + 0x20]
002b31ff: mov    dword ptr [rbx + 0x24], ecx
002b3202: mov    rcx, qword ptr [r14 + 0x270]
002b3209: test   rcx, rcx
002b320c: je     0x1802b38b4
002b3212: cmp    r15d, dword ptr [rcx + 0x18]
002b3216: jae    0x1802b38ba
002b321c: mov    ecx, dword ptr [rcx + r15*4 + 0x20]
002b3221: mov    dword ptr [rbx + 0x28], ecx
002b3224: jmp    0x1802b3373
002b3229: mov    eax, dword ptr [r14 + 0x1f8]
002b3230: mov    dword ptr [rbx + 0x24], eax
002b3233: mov    eax, dword ptr [r14 + 0x26c]
002b323a: mov    dword ptr [rbx + 0x28], eax
002b323d: jmp    0x1802b3373
002b3242: test   r13b, r13b
002b3245: jne    0x1802b3263
002b3247: xor    edx, edx
002b3249: mov    rcx, r12
002b324c: call   0x18214b6c0                              ; ʽʿʸʸʾʶʶʾʶʹʲ$$ʵʶʲʵʹʸʺʼʶʵʷ
002b3251: test   al, al
002b3253: jne    0x1802b3298
002b3255: xor    edx, edx
002b3257: mov    rcx, r12
002b325a: call   0x18214be10                              ; ʽʿʸʸʾʶʶʾʶʹʲ$$ˁʴˀʽʳʴʹʻʾʴʵ
002b325f: test   al, al
002b3261: jne    0x1802b3269
002b3263: mov    rdx, qword ptr [rsi + 0x48]
002b3267: jmp    0x1802b329c
002b3269: mov    rdx, qword ptr [rsi + 0x68]
002b326d: test   rdx, rdx
002b3270: je     0x1802b38b4
002b3276: mov    rax, qword ptr [rip + 0x39fcd5b]         ; [0x3caffd8] meta:NoteAnimator_TypeInfo
002b327d: mov    rcx, qword ptr [rax + 0xb8]
002b3284: movsxd rax, dword ptr [rcx + 8]
002b3288: cmp    eax, dword ptr [rdx + 0x18]
002b328b: jae    0x1802b38ba
002b3291: mov    rdx, qword ptr [rdx + rax*8 + 0x20]
002b3296: jmp    0x1802b329c
002b3298: mov    rdx, qword ptr [rsi + 0x70]
002b329c: mov    rax, rdx
002b329f: mov    rcx, rbx
002b32a2: mov    qword ptr [rbx], rdx
002b32a5: call   0x182f5fc00
002b32aa: mov    rdx, qword ptr [rsi + 0x58]
002b32ae: test   rdx, rdx
002b32b1: je     0x1802b38b4
002b32b7: mov    rax, qword ptr [rip + 0x39fcd1a]         ; [0x3caffd8] meta:NoteAnimator_TypeInfo
002b32be: mov    rcx, qword ptr [rax + 0xb8]
002b32c5: movsxd rax, dword ptr [rcx + 8]
002b32c9: cmp    eax, dword ptr [rdx + 0x18]
002b32cc: jae    0x1802b38ba
002b32d2: mov    rdx, qword ptr [rdx + rax*8 + 0x20]
002b32d7: lea    rcx, [rbx + 8]
002b32db: mov    qword ptr [rbx + 8], rdx
002b32df: call   0x182f5fc00
002b32e4: mov    rdx, qword ptr [rsi + 0x50]
002b32e8: test   rdx, rdx
002b32eb: je     0x1802b38b4
002b32f1: mov    rax, qword ptr [rip + 0x39fcce0]         ; [0x3caffd8] meta:NoteAnimator_TypeInfo
002b32f8: mov    rcx, qword ptr [rax + 0xb8]
002b32ff: movsxd rax, dword ptr [rcx + 8]
002b3303: cmp    eax, dword ptr [rdx + 0x18]
002b3306: jae    0x1802b38ba
002b330c: mov    rdx, qword ptr [rdx + rax*8 + 0x20]
002b3311: lea    rcx, [rbx + 0x18]
002b3315: mov    qword ptr [rbx + 0x18], rdx
002b3319: call   0x182f5fc00
002b331e: mov    byte ptr [rbx + 0x37], 0xff
002b3322: test   r14, r14
002b3325: je     0x1802b38b4
002b332b: cmp    byte ptr [rbp + 0x50], 0
002b332f: jne    0x1802b335f
002b3331: mov    eax, dword ptr [r14 + 0x268]
002b3338: mov    dword ptr [rbx + 0x2c], eax
002b333b: mov    rcx, qword ptr [r14 + 0x200]
002b3342: test   rcx, rcx
002b3345: je     0x1802b38b4
002b334b: cmp    r15d, dword ptr [rcx + 0x18]
002b334f: jae    0x1802b38ba
002b3355: mov    ecx, dword ptr [rcx + r15*4 + 0x20]
002b335a: mov    dword ptr [rbx + 0x24], ecx
002b335d: jmp    0x1802b3373
002b335f: mov    eax, dword ptr [r14 + 0x264]
002b3366: mov    dword ptr [rbx + 0x2c], eax
002b3369: mov    eax, dword ptr [r14 + 0x1f0]
002b3370: mov    dword ptr [rbx + 0x24], eax
002b3373: movdqa xmm0, xmmword ptr [rip + 0x2db0b45]      ; [0x3063ec0] xmm dbl=(0.007812501848093234, 0.007812501848093234) flt=(1.0, 1.0, 1.0, 1.0)
002b337b: lea    rcx, [rbp - 0x30]
002b337f: xor    edx, edx
002b3381: movaps xmmword ptr [rbp - 0x30], xmm0
002b3385: call   0x1801f2960                              ; UnityEngine.Color32$$op_Implicit
002b338a: jmp    0x1802b3507
002b338f: test   r13b, r13b
002b3392: jne    0x1802b33b4
002b3394: xor    edx, edx
002b3396: mov    rcx, r12
002b3399: call   0x18214b6c0                              ; ʽʿʸʸʾʶʶʾʶʹʲ$$ʵʶʲʵʹʸʺʼʶʵʷ
002b339e: test   al, al
002b33a0: jne    0x1802b3454
002b33a6: xor    edx, edx
002b33a8: mov    rcx, r12
002b33ab: call   0x18214be10                              ; ʽʿʸʸʾʶʶʾʶʹʲ$$ˁʴˀʽʳʴʹʻʾʴʵ
002b33b0: test   al, al
002b33b2: jne    0x1802b340e
002b33b4: mov    rdx, qword ptr [rsi + 0x88]
002b33bb: lea    rcx, [rbx + 8]
002b33bf: mov    qword ptr [rbx + 8], rdx
002b33c3: call   0x182f5fc00
002b33c8: mov    rdx, qword ptr [rsi + 0xa8]
002b33cf: test   rdx, rdx
002b33d2: je     0x1802b38b4
002b33d8: mov    rax, qword ptr [rip + 0x39fcbf9]         ; [0x3caffd8] meta:NoteAnimator_TypeInfo
002b33df: mov    rcx, qword ptr [rax + 0xb8]
002b33e6: movsxd rax, dword ptr [rcx + 8]
002b33ea: cmp    eax, dword ptr [rdx + 0x18]
002b33ed: jae    0x1802b38ba
002b33f3: mov    rdx, qword ptr [rdx + rax*8 + 0x20]
002b33f8: lea    rcx, [rbx + 0x10]
002b33fc: mov    qword ptr [rbx + 0x10], rdx
002b3400: call   0x182f5fc00
002b3405: mov    rdx, qword ptr [rsi + 0x80]
002b340c: jmp    0x1802b346f
002b340e: mov    rdx, qword ptr [rsi + 0x88]
002b3415: lea    rcx, [rbx + 8]
002b3419: mov    qword ptr [rbx + 8], rdx
002b341d: call   0x182f5fc00
002b3422: mov    rdx, qword ptr [rsi + 0xa0]
002b3429: test   rdx, rdx
002b342c: je     0x1802b38b4
002b3432: mov    rax, qword ptr [rip + 0x39fcb9f]         ; [0x3caffd8] meta:NoteAnimator_TypeInfo
002b3439: mov    rcx, qword ptr [rax + 0xb8]
002b3440: movsxd rax, dword ptr [rcx + 8]
002b3444: cmp    eax, dword ptr [rdx + 0x18]
002b3447: jae    0x1802b38ba
002b344d: mov    rdx, qword ptr [rdx + rax*8 + 0x20]
002b3452: jmp    0x1802b346f
002b3454: mov    rdx, qword ptr [rsi + 0x98]
002b345b: lea    rcx, [rbx + 8]
002b345f: mov    qword ptr [rbx + 8], rdx
002b3463: call   0x182f5fc00
002b3468: mov    rdx, qword ptr [rsi + 0x90]
002b346f: mov    rax, rdx
002b3472: mov    rcx, rbx
002b3475: mov    qword ptr [rbx], rdx
002b3478: call   0x182f5fc00
002b347d: xor    edx, edx
002b347f: mov    rcx, r12
002b3482: call   0x18214be20                              ; ʽʿʸʸʾʶʶʾʶʹʲ$$ˁʶˀʼʼʾʿʽʺʻʵ
002b3487: test   r14, r14
002b348a: je     0x1802b38b4
002b3490: test   al, al
002b3492: jne    0x1802b34dd
002b3494: cmp    byte ptr [rbp + 0x50], al
002b3497: jne    0x1802b34c7
002b3499: mov    rcx, qword ptr [r14 + 0x200]
002b34a0: test   rcx, rcx
002b34a3: je     0x1802b38b4
002b34a9: cmp    r15d, dword ptr [rcx + 0x18]
002b34ad: jae    0x1802b38ba
002b34b3: mov    ecx, dword ptr [rcx + r15*4 + 0x20]
002b34b8: mov    dword ptr [rbx + 0x24], ecx
002b34bb: mov    rcx, qword ptr [r14 + 0x270]
002b34c2: jmp    0x1802b3082
002b34c7: mov    eax, dword ptr [r14 + 0x264]
002b34ce: mov    dword ptr [rbx + 0x28], eax
002b34d1: mov    eax, dword ptr [r14 + 0x1f0]
002b34d8: mov    dword ptr [rbx + 0x24], eax
002b34db: jmp    0x1802b350a
002b34dd: cmp    byte ptr [rbp + 0x50], 0
002b34e1: mov    eax, dword ptr [r14 + 0x264]
002b34e8: mov    dword ptr [rbx + 0x24], eax
002b34eb: mov    eax, dword ptr [r14 + 0x264]
002b34f2: mov    dword ptr [rbx + 0x28], eax
002b34f5: lea    rax, [r14 + 0x264]
002b34fc: jne    0x1802b3505
002b34fe: lea    rax, [r14 + 0x1f8]
002b3505: mov    eax, dword ptr [rax]
002b3507: mov    dword ptr [rbx + 0x20], eax
002b350a: movaps xmmword ptr [rsp + 0x40], xmm6
002b350f: movss  xmm6, dword ptr [rip + 0x2db0959]        ; [0x3063e70] flt=255.0 i=1132396544
002b3517: test   r13b, r13b
002b351a: jne    0x1802b36e0
002b3520: xor    edx, edx
002b3522: mov    rcx, r12
002b3525: call   0x18214b6c0                              ; ʽʿʸʸʾʶʶʾʶʹʲ$$ʵʶʲʵʹʸʺʼʶʵʷ
002b352a: test   al, al
002b352c: je     0x1802b36e0
002b3532: movss  xmm2, dword ptr [rsi + 0x28]
002b3537: mulss  xmm2, dword ptr [rip + 0x2db0e79]        ; [0x30643b8] flt=0.8500000238418579 i=1062836634
002b353f: movaps xmmword ptr [rsp + 0x30], xmm7
002b3544: movss  xmm0, dword ptr [rsi + 0x24]
002b3549: xor    edx, edx
002b354b: mulss  xmm0, dword ptr [rip + 0x2db0e65]        ; [0x30643b8] flt=0.8500000238418579 i=1062836634
002b3553: mov    rcx, r12
002b3556: movss  dword ptr [rbx + 0x3c], xmm2
002b355b: movss  dword ptr [rbx + 0x38], xmm0
002b3560: call   0x18214be20                              ; ʽʿʸʸʾʶʶʾʶʹʲ$$ˁʶˀʼʼʾʿʽʺʻʵ
002b3565: test   al, al
002b3567: jne    0x1802b3573
002b3569: movss  xmm7, dword ptr [rip + 0x2db084b]        ; [0x3063dbc] flt=1.0 i=1065353216
002b3571: jmp    0x1802b357b
002b3573: movss  xmm7, dword ptr [rip + 0x2db087d]        ; [0x3063df8] flt=0.75 i=1061158912
002b357b: mov    eax, dword ptr [rbx + 0x20]
002b357e: movzx  ecx, al
002b3581: xor    edx, edx
002b3583: mov    dword ptr [rbp - 0x24], 0x3f59999a
002b358a: movd   xmm0, ecx
002b358e: mov    ecx, eax
002b3590: cvtdq2ps xmm0, xmm0
002b3593: shr    ecx, 8
002b3596: movzx  ecx, cl
002b3599: shr    eax, 0x10
002b359c: divss  xmm0, xmm6
002b35a0: movss  dword ptr [rbp - 0x30], xmm0
002b35a5: movd   xmm0, ecx
002b35a9: cvtdq2ps xmm0, xmm0
002b35ac: movzx  ecx, al
002b35af: divss  xmm0, xmm6
002b35b3: movss  dword ptr [rbp - 0x2c], xmm0
002b35b8: movd   xmm0, ecx
002b35bc: lea    rcx, [rbp - 0x30]
002b35c0: cvtdq2ps xmm0, xmm0
002b35c3: divss  xmm0, xmm6
002b35c7: movss  dword ptr [rbp - 0x28], xmm0
002b35cc: call   0x1801f2960                              ; UnityEngine.Color32$$op_Implicit
002b35d1: mov    dword ptr [rbx + 0x20], eax
002b35d4: mov    eax, dword ptr [rbx + 0x28]
002b35d7: movzx  ecx, al
002b35da: xor    edx, edx
002b35dc: movss  dword ptr [rbp - 0x24], xmm7
002b35e1: movd   xmm0, ecx
002b35e5: mov    ecx, eax
002b35e7: cvtdq2ps xmm0, xmm0
002b35ea: shr    ecx, 8
002b35ed: movzx  ecx, cl
002b35f0: shr    eax, 0x10
002b35f3: divss  xmm0, xmm6
002b35f7: movss  dword ptr [rbp - 0x30], xmm0
002b35fc: movd   xmm0, ecx
002b3600: cvtdq2ps xmm0, xmm0
002b3603: movzx  ecx, al
002b3606: divss  xmm0, xmm6
002b360a: movss  dword ptr [rbp - 0x2c], xmm0
002b360f: movd   xmm0, ecx
002b3613: lea    rcx, [rbp - 0x30]
002b3617: cvtdq2ps xmm0, xmm0
002b361a: divss  xmm0, xmm6
002b361e: movss  dword ptr [rbp - 0x28], xmm0
002b3623: call   0x1801f2960                              ; UnityEngine.Color32$$op_Implicit
002b3628: mov    dword ptr [rbx + 0x28], eax
002b362b: mov    eax, dword ptr [rbx + 0x24]
002b362e: movzx  ecx, al
002b3631: xor    edx, edx
002b3633: movss  dword ptr [rbp - 0x24], xmm7
002b3638: movd   xmm0, ecx
002b363c: mov    ecx, eax
002b363e: cvtdq2ps xmm0, xmm0
002b3641: shr    ecx, 8
002b3644: movzx  ecx, cl
002b3647: shr    eax, 0x10
002b364a: divss  xmm0, xmm6
002b364e: movss  dword ptr [rbp - 0x30], xmm0
002b3653: movd   xmm0, ecx
002b3657: cvtdq2ps xmm0, xmm0
002b365a: movzx  ecx, al
002b365d: divss  xmm0, xmm6
002b3661: movss  dword ptr [rbp - 0x2c], xmm0
002b3666: movd   xmm0, ecx
002b366a: lea    rcx, [rbp - 0x30]
002b366e: cvtdq2ps xmm0, xmm0
002b3671: divss  xmm0, xmm6
002b3675: movss  dword ptr [rbp - 0x28], xmm0
002b367a: call   0x1801f2960                              ; UnityEngine.Color32$$op_Implicit
002b367f: mov    dword ptr [rbx + 0x24], eax
002b3682: mov    eax, dword ptr [rbx + 0x2c]
002b3685: movzx  ecx, al
002b3688: xor    edx, edx
002b368a: movss  dword ptr [rbp - 0x24], xmm7
002b368f: movd   xmm0, ecx
002b3693: mov    ecx, eax
002b3695: cvtdq2ps xmm0, xmm0
002b3698: shr    ecx, 8
002b369b: movzx  ecx, cl
002b369e: shr    eax, 0x10
002b36a1: divss  xmm0, xmm6
002b36a5: movss  dword ptr [rbp - 0x30], xmm0
002b36aa: movd   xmm0, ecx
002b36ae: cvtdq2ps xmm0, xmm0
002b36b1: movzx  ecx, al
002b36b4: divss  xmm0, xmm6
002b36b8: movss  dword ptr [rbp - 0x2c], xmm0
002b36bd: movd   xmm0, ecx
002b36c1: lea    rcx, [rbp - 0x30]
002b36c5: cvtdq2ps xmm0, xmm0
002b36c8: divss  xmm0, xmm6
002b36cc: movss  dword ptr [rbp - 0x28], xmm0
002b36d1: call   0x1801f2960                              ; UnityEngine.Color32$$op_Implicit
002b36d6: movaps xmm7, xmmword ptr [rsp + 0x30]
002b36db: mov    dword ptr [rbx + 0x2c], eax
002b36de: jmp    0x1802b36f0
002b36e0: movss  xmm0, dword ptr [rsi + 0x28]
002b36e5: mov    eax, dword ptr [rsi + 0x24]
002b36e8: movss  dword ptr [rbx + 0x3c], xmm0
002b36ed: mov    dword ptr [rbx + 0x38], eax
002b36f0: test   dil, dil
002b36f3: je     0x1802b388b
002b36f9: xor    edx, edx
002b36fb: mov    rcx, r12
002b36fe: call   0x18214bb50                              ; ʽʿʸʸʾʶʶʾʶʹʲ$$ʾʿʺʺʿʸʶʴʾʺʶ
002b3703: test   al, al
002b3705: je     0x1802b388b
002b370b: mov    eax, dword ptr [rbx + 0x24]
002b370e: movzx  ecx, al
002b3711: movd   xmm3, ecx
002b3715: mov    ecx, eax
002b3717: shr    ecx, 8
002b371a: movzx  ecx, cl
002b371d: cvtdq2ps xmm3, xmm3
002b3720: movd   xmm2, ecx
002b3724: mov    ecx, eax
002b3726: shr    ecx, 0x10
002b3729: movzx  ecx, cl
002b372c: shr    eax, 0x18
002b372f: cvtdq2ps xmm2, xmm2
002b3732: movd   xmm1, ecx
002b3736: movd   xmm0, eax
002b373a: cvtdq2ps xmm1, xmm1
002b373d: cvtdq2ps xmm0, xmm0
002b3740: divss  xmm1, xmm6
002b3744: divss  xmm0, xmm6
002b3748: divss  xmm3, xmm6
002b374c: divss  xmm2, xmm6
002b3750: addss  xmm3, xmm3
002b3754: xor    edx, edx
002b3756: addss  xmm2, xmm2
002b375a: addss  xmm1, xmm1
002b375e: addss  xmm0, xmm0
002b3762: lea    rcx, [rbp - 0x30]
002b3766: movss  dword ptr [rbp - 0x30], xmm3
002b376b: movss  dword ptr [rbp - 0x2c], xmm2
002b3770: movss  dword ptr [rbp - 0x28], xmm1
002b3775: movss  dword ptr [rbp - 0x24], xmm0
002b377a: call   0x1801f2960                              ; UnityEngine.Color32$$op_Implicit
002b377f: mov    dword ptr [rbx + 0x24], eax
002b3782: mov    eax, dword ptr [rbx + 0x28]
002b3785: movzx  ecx, al
002b3788: movd   xmm3, ecx
002b378c: mov    ecx, eax
002b378e: shr    ecx, 8
002b3791: movzx  ecx, cl
002b3794: cvtdq2ps xmm3, xmm3
002b3797: movd   xmm2, ecx
002b379b: mov    ecx, eax
002b379d: shr    ecx, 0x10
002b37a0: movzx  ecx, cl
002b37a3: shr    eax, 0x18
002b37a6: cvtdq2ps xmm2, xmm2
002b37a9: movd   xmm1, ecx
002b37ad: movd   xmm0, eax
002b37b1: cvtdq2ps xmm1, xmm1
002b37b4: cvtdq2ps xmm0, xmm0
002b37b7: divss  xmm1, xmm6
002b37bb: divss  xmm0, xmm6
002b37bf: divss  xmm3, xmm6
002b37c3: divss  xmm2, xmm6
002b37c7: addss  xmm3, xmm3
002b37cb: xor    edx, edx
002b37cd: addss  xmm2, xmm2
002b37d1: addss  xmm1, xmm1
002b37d5: addss  xmm0, xmm0
002b37d9: lea    rcx, [rbp - 0x30]
002b37dd: movss  dword ptr [rbp - 0x30], xmm3
002b37e2: movss  dword ptr [rbp - 0x2c], xmm2
002b37e7: movss  dword ptr [rbp - 0x28], xmm1
002b37ec: movss  dword ptr [rbp - 0x24], xmm0
002b37f1: call   0x1801f2960                              ; UnityEngine.Color32$$op_Implicit
002b37f6: xor    edx, edx
002b37f8: mov    dword ptr [rbx + 0x28], eax
002b37fb: mov    rcx, r12
002b37fe: call   0x18214b5e0                              ; ʽʿʸʸʾʶʶʾʶʹʲ$$ʲʾʴʴˀʷˀʶʴʼʻ
002b3803: test   al, al
002b3805: jne    0x1802b3810
002b3807: mov    eax, dword ptr [r14 + 0x220]
002b380e: jmp    0x1802b3817
002b3810: mov    eax, dword ptr [r14 + 0x1f8]
002b3817: movzx  ecx, al
002b381a: movd   xmm3, ecx
002b381e: mov    ecx, eax
002b3820: shr    ecx, 8
002b3823: movzx  ecx, cl
002b3826: cvtdq2ps xmm3, xmm3
002b3829: movd   xmm2, ecx
002b382d: mov    ecx, eax
002b382f: shr    ecx, 0x10
002b3832: movzx  ecx, cl
002b3835: shr    eax, 0x18
002b3838: cvtdq2ps xmm2, xmm2
002b383b: movd   xmm1, ecx
002b383f: movd   xmm0, eax
002b3843: cvtdq2ps xmm1, xmm1
002b3846: cvtdq2ps xmm0, xmm0
002b3849: divss  xmm1, xmm6
002b384d: divss  xmm0, xmm6
002b3851: divss  xmm3, xmm6
002b3855: divss  xmm2, xmm6
002b3859: addss  xmm3, xmm3
002b385d: xor    edx, edx
002b385f: addss  xmm2, xmm2
002b3863: addss  xmm1, xmm1
002b3867: addss  xmm0, xmm0
002b386b: lea    rcx, [rbp - 0x30]
002b386f: movss  dword ptr [rbp - 0x30], xmm3
002b3874: movss  dword ptr [rbp - 0x2c], xmm2
002b3879: movss  dword ptr [rbp - 0x28], xmm1
002b387e: movss  dword ptr [rbp - 0x24], xmm0
002b3883: call   0x1801f2960                              ; UnityEngine.Color32$$op_Implicit
002b3888: mov    dword ptr [rbx + 0x20], eax
002b388b: movaps xmm6, xmmword ptr [rsp + 0x40]
002b3890: mov    r14, qword ptr [rsp + 0x98]
002b3898: mov    r13, qword ptr [rsp + 0x90]
002b38a0: mov    rdi, qword ptr [rsp + 0x80]
002b38a8: add    rsp, 0x50
002b38ac: pop    r15
002b38ae: pop    r12
002b38b0: pop    rsi
002b38b1: pop    rbx
002b38b2: pop    rbp
002b38b3: ret    
002b38b4: call   0x182f60c50
002b38b9: int3   
002b38ba: call   0x182f60c40
002b38bf: int3   
002b38c0: push   rbx
002b38c2: push   rbp
002b38c3: push   rsi
002b38c4: push   rdi
002b38c5: push   r14
002b38c7: sub    rsp, 0x30
002b38cb: cmp    byte ptr [rip + 0x3c59f57], 0            ; [0x3f0d829] (bss)
002b38d2: mov    edi, r9d
002b38d5: mov    ebp, r8d
002b38d8: mov    rsi, rdx
002b38db: mov    rbx, rcx
002b38de: jne    0x1802b38f3
002b38e0: lea    rcx, [rip + 0x39fc7a9]                   ; [0x3cb0090] meta:NoteContainerUtils_TypeInfo
002b38e7: call   0x182f609b0
002b38ec: mov    byte ptr [rip + 0x3c59f36], 1            ; [0x3f0d829] (bss)
002b38f3: xor    r14d, r14d
002b38f6: xor    edx, edx
002b38f8: mov    rcx, rbx
002b38fb: mov    word ptr [rbx + 0x32], r14w
002b3900: mov    qword ptr [rbx], r14
002b3903: call   0x182f5fc00
002b3908: lea    rcx, [rbx + 8]
002b390c: mov    qword ptr [rbx + 8], r14
002b3910: xor    edx, edx
002b3912: call   0x182f5fc00
002b3917: lea    rcx, [rbx + 0x10]
002b391b: mov    qword ptr [rbx + 0x10], r14
002b391f: xor    edx, edx
002b3921: call   0x182f5fc00
002b3926: lea    rcx, [rbx + 0x18]
002b392a: mov    qword ptr [rbx + 0x18], r14
002b392e: xor    edx, edx
002b3930: call   0x182f5fc00
002b3935: mov    rax, qword ptr [rip + 0x39fc754]         ; [0x3cb0090] meta:NoteContainerUtils_TypeInfo
002b393c: cmp    dword ptr [rax + 0xe0], r14d
002b3943: jne    0x1802b3954
002b3945: mov    rcx, rax
002b3948: call   0x182f60cf0
002b394d: mov    rax, qword ptr [rip + 0x39fc73c]         ; [0x3cb0090] meta:NoteContainerUtils_TypeInfo
002b3954: mov    rax, qword ptr [rax + 0xb8]
002b395b: mov    r8d, edi
002b395e: mov    r9, qword ptr [rsp + 0x80]
002b3966: mov    rdx, rsi
002b3969: mov    qword ptr [rsp + 0x28], r14
002b396e: mov    ecx, dword ptr [rax]
002b3970: mov    dword ptr [rbx + 0x20], ecx
002b3973: mov    rax, qword ptr [rip + 0x39fc716]         ; [0x3cb0090] meta:NoteContainerUtils_TypeInfo
002b397a: mov    rcx, qword ptr [rax + 0xb8]
002b3981: mov    eax, dword ptr [rcx]
002b3983: mov    dword ptr [rbx + 0x24], eax
002b3986: mov    rax, qword ptr [rip + 0x39fc703]         ; [0x3cb0090] meta:NoteContainerUtils_TypeInfo
002b398d: mov    rcx, qword ptr [rax + 0xb8]
002b3994: mov    eax, dword ptr [rcx]
002b3996: mov    dword ptr [rbx + 0x28], eax
002b3999: mov    rax, qword ptr [rip + 0x39fc6f0]         ; [0x3cb0090] meta:NoteContainerUtils_TypeInfo
002b39a0: mov    rcx, qword ptr [rax + 0xb8]
002b39a7: mov    eax, dword ptr [rcx]
002b39a9: movzx  ecx, word ptr [rsp + 0x88]
002b39b1: mov    dword ptr [rbx + 0x2c], eax
002b39b4: test   ebp, ebp
002b39b6: je     0x1802b39de
002b39b8: movzx  eax, byte ptr [rsp + 0x90]
002b39c0: neg    cx
002b39c3: mov    word ptr [rbx + 0x30], cx
002b39c7: mov    rcx, rbx
002b39ca: mov    byte ptr [rsp + 0x20], al
002b39ce: call   0x1802b3b60                              ; ʳʻˁʾʺʳʽʸʳʽʲ$$ʼʾʹʺʻʴʿʲʲʲʻ
002b39d3: add    rsp, 0x30
002b39d7: pop    r14
002b39d9: pop    rdi
002b39da: pop    rsi
002b39db: pop    rbp
002b39dc: pop    rbx
002b39dd: ret    
002b39de: mov    eax, 0xffffff70
002b39e3: sub    ax, cx
002b39e6: mov    rcx, rbx
002b39e9: mov    word ptr [rbx + 0x30], ax
002b39ed: movzx  eax, byte ptr [rsp + 0x90]
002b39f5: mov    byte ptr [rsp + 0x20], al
002b39f9: call   0x1802b2bf0                              ; ʳʻˁʾʺʳʽʸʳʽʲ$$ʸʸʷʵˀʲʳʹʴʼʹ
002b39fe: add    rsp, 0x30
002b3a02: pop    r14
002b3a04: pop    rdi
002b3a05: pop    rsi
002b3a06: pop    rbp
002b3a07: pop    rbx
002b3a08: ret    
