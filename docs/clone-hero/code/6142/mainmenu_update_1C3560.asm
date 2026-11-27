001c3560: push   r14
001c3562: sub    rsp, 0x50
001c3566: cmp    byte ptr [rip + 0x3d494e4], 0            ; [0x3f0ca51] (bss)
001c356d: mov    r14, rcx
001c3570: jne    0x1801c360d
001c3576: lea    rcx, [rip + 0x3b472b3]                   ; [0x3d0a830] metamethod:Method$UnityEngine.Application.Quit()
001c357d: call   0x182f609b0
001c3582: lea    rcx, [rip + 0x3b058cf]                   ; [0x3cc8e58] meta:ColorProfileEditor_TypeInfo
001c3589: call   0x182f609b0
001c358e: lea    rcx, [rip + 0x3b2c2fb]                   ; [0x3cef890] meta:GlobalVariables_TypeInfo
001c3595: call   0x182f609b0
001c359a: lea    rcx, [rip + 0x3b3d527]                   ; [0x3d00ac8] metamethod:Method$MainMenu.ʵʴʸʳʻʼʴʼʶʾʴ()
001c35a1: call   0x182f609b0
001c35a6: lea    rcx, [rip + 0x3b3d5db]                   ; [0x3d00b88] metamethod:Method$MainMenu.ʵʾʳʻʺʷʵʲʲʸʻ()
001c35ad: call   0x182f609b0
001c35b2: lea    rcx, [rip + 0x3b3d8bf]                   ; [0x3d00e78] metamethod:Method$MainMenu.ʶʿʽʼʺˁʲʴʻʻʺ()
001c35b9: call   0x182f609b0
001c35be: lea    rcx, [rip + 0x3ae645b]                   ; [0x3ca9a20] meta:ConfirmationMenu.ʿʳʿʿˀʲʾʸʶʽʷ_TypeInfo
001c35c5: call   0x182f609b0
001c35ca: lea    rcx, [rip + 0x3af6def]                   ; [0x3cba3c0] str:'isEOL'
001c35d1: call   0x182f609b0
001c35d6: lea    rcx, [rip + 0x3b3279b]                   ; [0x3cf5d78] str:'OK'
001c35dd: call   0x182f609b0
001c35e2: lea    rcx, [rip + 0x3aeb1ef]                   ; [0x3cae7d8] str:'Quit'
001c35e9: call   0x182f609b0
001c35ee: lea    rcx, [rip + 0x3b23fa3]                   ; [0x3ce7598] str:'Visit Website'
001c35f5: call   0x182f609b0
001c35fa: lea    rcx, [rip + 0x3b1716f]                   ; [0x3cda770] str:'Go to Discord'
001c3601: call   0x182f609b0
001c3606: mov    byte ptr [rip + 0x3d49444], 1            ; [0x3f0ca51] (bss)
001c360d: mov    qword ptr [rsp + 0x60], rbx
001c3612: xor    edx, edx
001c3614: mov    qword ptr [rsp + 0x68], rbp
001c3619: mov    ecx, 0x20
001c361e: mov    qword ptr [rsp + 0x70], rsi
001c3623: mov    qword ptr [rsp + 0x78], rdi
001c3628: call   0x1828c4460                              ; UnityEngine.Input$$GetKeyUp
001c362d: test   al, al
001c362f: je     0x1801c3760
001c3635: mov    rcx, qword ptr [rip + 0x3b0581c]         ; [0x3cc8e58] meta:ColorProfileEditor_TypeInfo
001c363c: cmp    dword ptr [rcx + 0xe0], 0
001c3643: jne    0x1801c364a
001c3645: call   0x182f60cf0
001c364a: xor    ecx, ecx
001c364c: call   0x1800a4590                              ; ColorProfileEditor$$ʿʳʶʵʻʷʾʿˁʺʿ
001c3651: test   al, al
001c3653: jne    0x1801c3760
001c3659: xor    ecx, ecx
001c365b: call   0x180101220                              ; SongPathsManager$$ʿʳʶʵʻʷʾʿˁʺʿ
001c3660: test   al, al
001c3662: jne    0x1801c3760
001c3668: mov    rcx, qword ptr [r14 + 0x140]
001c366f: test   rcx, rcx
001c3672: je     0x1801c3b93
001c3678: xor    edx, edx
001c367a: call   0x180062ef0                              ; Rewired.UI.ControlMapper.ControlMapper$$get_isOpen
001c367f: test   al, al
001c3681: jne    0x1801c3760
001c3687: mov    rcx, qword ptr [r14 + 0x140]
001c368e: test   rcx, rcx
001c3691: je     0x1801c3b93
001c3697: xor    edx, edx
001c3699: call   0x182877c80                              ; UnityEngine.Behaviour$$get_enabled
001c369e: test   al, al
001c36a0: je     0x1801c3760
001c36a6: mov    rax, qword ptr [rip + 0x3b2c1e3]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
001c36ad: cmp    dword ptr [rax + 0xe0], 0
001c36b4: jne    0x1801c36c5
001c36b6: mov    rcx, rax
001c36b9: call   0x182f60cf0
001c36be: mov    rax, qword ptr [rip + 0x3b2c1cb]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
001c36c5: mov    rax, qword ptr [rax + 0xb8]
001c36cc: mov    rsi, qword ptr [rax + 8]
001c36d0: test   rsi, rsi
001c36d3: je     0x1801c3b93
001c36d9: mov    rsi, qword ptr [rsi + 0x38]
001c36dd: test   rsi, rsi
001c36e0: je     0x1801c3b93
001c36e6: xor    ebx, ebx
001c36e8: xor    eax, eax
001c36ea: nop    word ptr [rax + rax]
001c36f0: cmp    eax, dword ptr [rsi + 0x18]
001c36f3: jge    0x1801c3740
001c36f5: cmp    ebx, dword ptr [rsi + 0x18]
001c36f8: jae    0x1801c3b99
001c36fe: movsxd rax, ebx
001c3701: mov    rdi, qword ptr [rsi + rax*8 + 0x20]
001c3706: test   rdi, rdi
001c3709: je     0x1801c3b93
001c370f: xor    edx, edx
001c3711: mov    rcx, rdi
001c3714: call   0x180337540                              ; ˁʻʽʷʽʻʾʵʷˀʶ$$ʳʷʻʿʻʲʿʾʵʷʶ
001c3719: test   al, al
001c371b: je     0x1801c373a
001c371d: mov    rcx, qword ptr [rdi + 0x20]
001c3721: test   rcx, rcx
001c3724: je     0x1801c3b93
001c372a: mov    rax, qword ptr [rcx]
001c372d: mov    rdx, qword ptr [rax + 0x470]
001c3734: call   qword ptr [rax + 0x468]
001c373a: inc    ebx
001c373c: mov    eax, ebx
001c373e: jmp    0x1801c36f0
001c3740: mov    rcx, qword ptr [r14 + 0x140]
001c3747: test   rcx, rcx
001c374a: je     0x1801c3b93
001c3750: xor    edx, edx
001c3752: call   0x180058640                              ; Rewired.UI.ControlMapper.ControlMapper$$Open
001c3757: xor    edx, edx
001c3759: mov    cl, 1
001c375b: call   0x18285e3f0                              ; UnityEngine.Cursor$$set_visible
001c3760: cmp    byte ptr [r14 + 0x1b0], 0
001c3768: je     0x1801c38a1
001c376e: mov    rcx, qword ptr [rip + 0x3af6c4b]         ; [0x3cba3c0] str:'isEOL'
001c3775: xor    r8d, r8d
001c3778: xor    edx, edx
001c377a: call   0x182881160                              ; UnityEngine.PlayerPrefs$$GetInt
001c377f: test   eax, eax
001c3781: jne    0x1801c38a1
001c3787: mov    rdx, qword ptr [rip + 0x3b2c102]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
001c378e: cmp    dword ptr [rdx + 0xe0], eax
001c3794: jne    0x1801c37a5
001c3796: mov    rcx, rdx
001c3799: call   0x182f60cf0
001c379e: mov    rdx, qword ptr [rip + 0x3b2c0eb]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
001c37a5: mov    rax, qword ptr [rdx + 0xb8]
001c37ac: mov    r9, qword ptr [rax + 8]
001c37b0: test   r9, r9
001c37b3: je     0x1801c3b93
001c37b9: mov    r9, qword ptr [r9 + 0x38]
001c37bd: test   r9, r9
001c37c0: je     0x1801c3b93
001c37c6: mov    r10d, dword ptr [r9 + 0x18]
001c37ca: xor    ecx, ecx
001c37cc: xor    eax, eax
001c37ce: nop    
001c37d0: cmp    eax, r10d
001c37d3: jge    0x1801c38a8
001c37d9: cmp    ecx, r10d
001c37dc: jae    0x1801c3b99
001c37e2: movsxd rax, ecx
001c37e5: mov    r8, qword ptr [r9 + rax*8 + 0x20]
001c37ea: test   r8, r8
001c37ed: je     0x1801c3b93
001c37f3: cmp    qword ptr [r8 + 0x10], 0
001c37f8: je     0x1801c3810
001c37fa: mov    rax, qword ptr [r14 + 0x158]
001c3801: test   rax, rax
001c3804: je     0x1801c3b93
001c380a: cmp    byte ptr [rax + 0x38], 0
001c380e: je     0x1801c3816
001c3810: inc    ecx
001c3812: mov    eax, ecx
001c3814: jmp    0x1801c37d0
001c3816: mov    rcx, qword ptr [rip + 0x3ae6203]         ; [0x3ca9a20] meta:ConfirmationMenu.ʿʳʿʿˀʲʾʸʶʽʷ_TypeInfo
001c381d: mov    rbp, rax
001c3820: mov    rsi, qword ptr [r14 + 0x1c0]
001c3827: call   0x182f60c00
001c382c: mov    r8, qword ptr [rip + 0x3b3d645]          ; [0x3d00e78] metamethod:Method$MainMenu.ʶʿʽʼʺˁʲʴʻʻʺ()
001c3833: xor    r9d, r9d
001c3836: mov    rdx, r14
001c3839: mov    rcx, rax
001c383c: mov    rdi, rax
001c383f: call   0x180026bd0                              ; UnityEngine.AI.NavMesh.OnNavMeshPreUpdate$$.ctor
001c3844: mov    rcx, qword ptr [rip + 0x3ae61d5]         ; [0x3ca9a20] meta:ConfirmationMenu.ʿʳʿʿˀʲʾʸʶʽʷ_TypeInfo
001c384b: call   0x182f60c00
001c3850: mov    r8, qword ptr [rip + 0x3b3d271]          ; [0x3d00ac8] metamethod:Method$MainMenu.ʵʴʸʳʻʼʴʼʶʾʴ()
001c3857: xor    r9d, r9d
001c385a: mov    rdx, r14
001c385d: mov    rcx, rax
001c3860: mov    rbx, rax
001c3863: call   0x180026bd0                              ; UnityEngine.AI.NavMesh.OnNavMeshPreUpdate$$.ctor
001c3868: mov    r9, qword ptr [r14 + 0x1b8]
001c386f: mov    ecx, 0x47
001c3874: mov    rax, qword ptr [rip + 0x3b324fd]         ; [0x3cf5d78] str:'OK'
001c387b: mov    r8, rsi
001c387e: mov    qword ptr [rsp + 0x38], r9
001c3883: mov    rdx, rbp
001c3886: mov    r9, qword ptr [rip + 0x3b23d0b]          ; [0x3ce7598] str:'Visit Website'
001c388d: mov    qword ptr [rsp + 0x30], rbx
001c3892: mov    qword ptr [rsp + 0x28], rdi
001c3897: mov    qword ptr [rsp + 0x20], rax
001c389c: call   0x182c456a0
001c38a1: mov    rdx, qword ptr [rip + 0x3b2bfe8]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
001c38a8: cmp    byte ptr [r14 + 0x1e0], 0
001c38b0: je     0x1801c396c
001c38b6: cmp    dword ptr [rdx + 0xe0], 0
001c38bd: jne    0x1801c38ce
001c38bf: mov    rcx, rdx
001c38c2: call   0x182f60cf0
001c38c7: mov    rdx, qword ptr [rip + 0x3b2bfc2]         ; [0x3cef890] meta:GlobalVariables_TypeInfo
001c38ce: mov    rax, qword ptr [rdx + 0xb8]
001c38d5: mov    r9, qword ptr [rax + 8]
001c38d9: test   r9, r9
001c38dc: je     0x1801c3b93
001c38e2: mov    r9, qword ptr [r9 + 0x38]
001c38e6: test   r9, r9
001c38e9: je     0x1801c3b93
001c38ef: mov    r10d, dword ptr [r9 + 0x18]
001c38f3: xor    ecx, ecx
001c38f5: xor    eax, eax
001c38f7: cmp    eax, r10d
001c38fa: jge    0x1801c396c
001c38fc: cmp    ecx, r10d
001c38ff: jae    0x1801c3b99
001c3905: movsxd rax, ecx
001c3908: mov    r8, qword ptr [r9 + rax*8 + 0x20]
001c390d: test   r8, r8
001c3910: je     0x1801c3b93
001c3916: cmp    qword ptr [r8 + 0x10], 0
001c391b: je     0x1801c3933
001c391d: mov    rax, qword ptr [r14 + 0x158]
001c3924: test   rax, rax
001c3927: je     0x1801c3b93
001c392d: cmp    byte ptr [rax + 0x38], 0
001c3931: je     0x1801c3939
001c3933: inc    ecx
001c3935: mov    eax, ecx
001c3937: jmp    0x1801c38f7
001c3939: xor    r8d, r8d
001c393c: lea    rcx, [rsp + 0x40]
001c3941: mov    rdx, r14
001c3944: call   0x1801c1420                              ; MainMenu$$ʳʷʳʸʺʳʾʲʲʽʼ
001c3949: xor    edx, edx
001c394b: lea    rcx, [rsp + 0x40]
001c3950: movups xmm0, xmmword ptr [rax]
001c3953: movaps xmmword ptr [rsp + 0x40], xmm0
001c3958: call   0x18272b3b0                              ; Cysharp.Threading.Tasks.UniTaskExtensions$$Forget
