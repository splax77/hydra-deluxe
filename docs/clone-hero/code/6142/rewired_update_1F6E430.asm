01f6e430: mov    dword ptr [rsp + 8], ecx
01f6e434: push   rbx
01f6e435: sub    rsp, 0x60
01f6e439: mov    ebx, ecx
01f6e43b: cmp    byte ptr [rip + 0x1fa8d75], 0            ; [0x3f171b7] (bss)
01f6e442: jne    0x181f6e463
01f6e444: lea    rcx, [rip + 0x1d51bdd]                   ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
01f6e44b: call   0x182f609b0
01f6e450: lea    rcx, [rip + 0x1d7d0c9]                   ; [0x3ceb520] metamethod:Method$Rewired.Utils.Classes.Utility.ValueWatcher<string>.get_value()
01f6e457: call   0x182f609b0
01f6e45c: mov    byte ptr [rip + 0x1fa8d54], 1            ; [0x3f171b7] (bss)
01f6e463: mov    rax, qword ptr [rip + 0x1d51bbe]         ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
01f6e46a: cmp    dword ptr [rax + 0xe0], 0
01f6e471: jne    0x181f6e482
01f6e473: mov    rcx, rax
01f6e476: call   0x182f60cf0
01f6e47b: mov    rax, qword ptr [rip + 0x1d51ba6]         ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
01f6e482: mov    rax, qword ptr [rax + 0xb8]
01f6e489: cmp    byte ptr [rax + 0x38], 0
01f6e48d: je     0x181f6e930
01f6e493: mov    qword ptr [rsp + 0x48], 0
01f6e49c: mov    rdx, qword ptr [rip + 0x1d51b85]         ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
01f6e4a3: cmp    dword ptr [rdx + 0xe0], 0
01f6e4aa: jne    0x181f6e4bb
01f6e4ac: mov    rcx, rdx
01f6e4af: call   0x182f60cf0
01f6e4b4: mov    rdx, qword ptr [rip + 0x1d51b6d]         ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
01f6e4bb: cmp    byte ptr [rip + 0x1fa8c91], 0            ; [0x3f17153] (bss)
01f6e4c2: jne    0x181f6e4de
01f6e4c4: lea    rcx, [rip + 0x1d51b5d]                   ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
01f6e4cb: call   0x182f609b0
01f6e4d0: mov    byte ptr [rip + 0x1fa8c7c], 1            ; [0x3f17153] (bss)
01f6e4d7: mov    rdx, qword ptr [rip + 0x1d51b4a]         ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
01f6e4de: cmp    dword ptr [rdx + 0xe0], 0
01f6e4e5: jne    0x181f6e4f6
01f6e4e7: mov    rcx, rdx
01f6e4ea: call   0x182f60cf0
01f6e4ef: mov    rdx, qword ptr [rip + 0x1d51b32]         ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
01f6e4f6: mov    rax, qword ptr [rdx + 0xb8]
01f6e4fd: mov    ecx, dword ptr [rax + 0xf0]
01f6e503: inc    ecx
01f6e505: mov    dword ptr [rax + 0xf0], ecx
01f6e50b: mov    rcx, qword ptr [rip + 0x1d51b16]         ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
01f6e512: mov    rax, qword ptr [rcx + 0xb8]
01f6e519: cmp    dword ptr [rax + 0x48], ebx
01f6e51c: je     0x181f6e544
01f6e51e: cmp    dword ptr [rcx + 0xe0], 0
01f6e525: jne    0x181f6e533
01f6e527: call   0x182f60cf0
01f6e52c: mov    rcx, qword ptr [rip + 0x1d51af5]         ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
01f6e533: mov    rax, qword ptr [rcx + 0xb8]
01f6e53a: mov    dword ptr [rax + 0x48], ebx
01f6e53d: mov    rcx, qword ptr [rip + 0x1d51ae4]         ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
01f6e544: cmp    dword ptr [rcx + 0xe0], 0
01f6e54b: jne    0x181f6e559
01f6e54d: call   0x182f60cf0
01f6e552: mov    rcx, qword ptr [rip + 0x1d51acf]         ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
01f6e559: cmp    byte ptr [rip + 0x1fa79e4], 0            ; [0x3f15f44] (bss)
01f6e560: jne    0x181f6e57c
01f6e562: lea    rcx, [rip + 0x1d51abf]                   ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
01f6e569: call   0x182f609b0
01f6e56e: mov    byte ptr [rip + 0x1fa79cf], 1            ; [0x3f15f44] (bss)
01f6e575: mov    rcx, qword ptr [rip + 0x1d51aac]         ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
01f6e57c: cmp    dword ptr [rcx + 0xe0], 0
01f6e583: jne    0x181f6e591
01f6e585: call   0x182f60cf0
01f6e58a: mov    rcx, qword ptr [rip + 0x1d51a97]         ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
01f6e591: mov    rax, qword ptr [rcx + 0xb8]
01f6e598: cmp    dword ptr [rax + 0x58], 0
01f6e59c: je     0x181f6e5fd
01f6e59e: cmp    dword ptr [rcx + 0xe0], 0
01f6e5a5: jne    0x181f6e5b3
01f6e5a7: call   0x182f60cf0
01f6e5ac: mov    rcx, qword ptr [rip + 0x1d51a75]         ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
01f6e5b3: mov    rax, qword ptr [rcx + 0xb8]
01f6e5ba: mov    rdx, qword ptr [rax + 0xe8]
01f6e5c1: test   rdx, rdx
01f6e5c4: je     0x181f6e941
01f6e5ca: mov    rdx, qword ptr [rdx + 0x40]
01f6e5ce: test   rdx, rdx
01f6e5d1: je     0x181f6e93c
01f6e5d7: mov    rdx, qword ptr [rdx + 0x18]
01f6e5db: mov    qword ptr [rax + 0x70], rdx
01f6e5df: mov    rax, qword ptr [rip + 0x1d51a42]         ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
01f6e5e6: mov    rcx, qword ptr [rax + 0xb8]
01f6e5ed: add    rcx, 0x70
01f6e5f1: call   0x182f5fc00
01f6e5f6: mov    rcx, qword ptr [rip + 0x1d51a2b]         ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
01f6e5fd: cmp    dword ptr [rcx + 0xe0], 0
01f6e604: jne    0x181f6e612
01f6e606: call   0x182f60cf0
01f6e60b: mov    rcx, qword ptr [rip + 0x1d51a16]         ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
01f6e612: mov    rax, qword ptr [rcx + 0xb8]
01f6e619: cmp    byte ptr [rax + 0x5c], 0
01f6e61d: je     0x181f6e690
01f6e61f: cmp    dword ptr [rcx + 0xe0], 0
01f6e626: jne    0x181f6e634
01f6e628: call   0x182f60cf0
01f6e62d: mov    rcx, qword ptr [rip + 0x1d519f4]         ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
01f6e634: mov    rax, qword ptr [rcx + 0xb8]
01f6e63b: mov    rcx, qword ptr [rax + 0x60]
01f6e63f: test   rcx, rcx
01f6e642: je     0x181f6e950
01f6e648: xor    edx, edx
01f6e64a: call   0x181e93c90                              ; Rewired.Utils.Classes.Utility.TimerAbs$$Update
01f6e64f: test   al, al
01f6e651: jne    0x181f6e874
01f6e657: mov    rcx, qword ptr [rip + 0x1d519ca]         ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
01f6e65e: cmp    dword ptr [rcx + 0xe0], 0
01f6e665: jne    0x181f6e66c
01f6e667: call   0x182f60cf0
01f6e66c: xor    ecx, ecx
01f6e66e: call   0x181f78c90                              ; Rewired.ReInput$$yGsKFdCHEUeXacXNhgBTYuBVKDpV
01f6e673: test   rax, rax
01f6e676: je     0x181f6e946
01f6e67c: xor    r8d, r8d
01f6e67f: mov    edx, ebx
01f6e681: mov    rcx, rax
01f6e684: call   0x181d976e0                              ; LHUyZCbZkUmoIvhBPcigyMCsmdsh$$KyPfMaKPAghndCYSrPTirBvfhcCd
01f6e689: mov    rcx, qword ptr [rip + 0x1d51998]         ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
01f6e690: cmp    dword ptr [rcx + 0xe0], 0
01f6e697: jne    0x181f6e6a5
01f6e699: call   0x182f60cf0
01f6e69e: mov    rcx, qword ptr [rip + 0x1d51983]         ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
01f6e6a5: mov    rax, qword ptr [rcx + 0xb8]
01f6e6ac: mov    rcx, qword ptr [rax + 0xe8]
01f6e6b3: test   rcx, rcx
01f6e6b6: je     0x181f6e95f
01f6e6bc: xor    edx, edx
01f6e6be: call   0x181d94fe0                              ; Rewired.ReInput.DLvjiElBCvwAJXOqZxpRSCgjuRcA$$lYHZrYcoRyDUPZlOHliDYQVKpuNC
01f6e6c3: mov    rax, qword ptr [rip + 0x1d5195e]         ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
01f6e6ca: mov    rcx, qword ptr [rax + 0xb8]
01f6e6d1: mov    rax, qword ptr [rcx + 0x158]
01f6e6d8: test   rax, rax
01f6e6db: je     0x181f6e6eb
01f6e6dd: mov    r8, qword ptr [rax + 0x28]
01f6e6e1: mov    edx, ebx
01f6e6e3: mov    rcx, qword ptr [rax + 0x40]
01f6e6e7: call   qword ptr [rax + 0x18]
01f6e6ea: nop    
01f6e6eb: mov    rcx, qword ptr [rip + 0x1d51936]         ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
01f6e6f2: cmp    dword ptr [rcx + 0xe0], 0
01f6e6f9: jne    0x181f6e700
01f6e6fb: call   0x182f60cf0
01f6e700: mov    rax, qword ptr [rip + 0x1d51921]         ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
01f6e707: mov    rcx, qword ptr [rax + 0xb8]
01f6e70e: mov    rcx, qword ptr [rcx + 8]
01f6e712: test   rcx, rcx
01f6e715: je     0x181f6e95a
01f6e71b: mov    rax, qword ptr [rcx]
01f6e71e: mov    r8, qword ptr [rax + 0x1d0]
01f6e725: mov    edx, ebx
01f6e727: call   qword ptr [rax + 0x1c8]
01f6e72d: mov    rcx, qword ptr [rip + 0x1d518f4]         ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
01f6e734: mov    rax, qword ptr [rcx + 0xb8]
01f6e73b: cmp    qword ptr [rax + 0x110], 0
01f6e743: je     0x181f6e77f
01f6e745: cmp    dword ptr [rcx + 0xe0], 0
01f6e74c: jne    0x181f6e75a
01f6e74e: call   0x182f60cf0
01f6e753: mov    rcx, qword ptr [rip + 0x1d518ce]         ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
01f6e75a: mov    rax, qword ptr [rcx + 0xb8]
01f6e761: mov    rcx, qword ptr [rax + 0x110]
01f6e768: test   rcx, rcx
01f6e76b: je     0x181f6e955
01f6e771: xor    edx, edx
01f6e773: call   0x181e57b40                              ; Rewired.Utils.SafeAction$$Invoke
01f6e778: mov    rcx, qword ptr [rip + 0x1d518a9]         ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
01f6e77f: cmp    dword ptr [rcx + 0xe0], 0
01f6e786: jne    0x181f6e794
01f6e788: call   0x182f60cf0
01f6e78d: mov    rcx, qword ptr [rip + 0x1d51894]         ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
01f6e794: mov    rax, qword ptr [rcx + 0xb8]
01f6e79b: mov    rcx, qword ptr [rax + 0x18]
01f6e79f: test   rcx, rcx
01f6e7a2: je     0x181f6e936
01f6e7a8: xor    r8d, r8d
01f6e7ab: mov    edx, ebx
01f6e7ad: call   0x181eeb1f0                              ; klsJZEbePNFHOElxoemRqoRxlknQ$$rjuNgJEtleGMDzbODDOmKqpHPbf
01f6e7b2: mov    rcx, qword ptr [rip + 0x1d5186f]         ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
01f6e7b9: mov    rax, qword ptr [rcx + 0xb8]
01f6e7c0: mov    r9, qword ptr [rax + 0x160]
01f6e7c7: test   r9, r9
01f6e7ca: jne    0x181f6e7e6
01f6e7cc: cmp    dword ptr [rcx + 0xe0], 0
01f6e7d3: jne    0x181f6e7da
01f6e7d5: call   0x182f60cf0
01f6e7da: xor    ecx, ecx
01f6e7dc: call   0x181f747e0                              ; Rewired.ReInput$$gwsEKLEaxebYwRzbcUfySchfmZldb
01f6e7e1: jmp    0x181f6e930
01f6e7e6: mov    r8, qword ptr [r9 + 0x28]
01f6e7ea: mov    edx, ebx
01f6e7ec: mov    rcx, qword ptr [r9 + 0x40]
01f6e7f0: call   qword ptr [r9 + 0x18]
01f6e7f4: nop    
01f6e7f5: mov    rcx, qword ptr [rip + 0x1d5182c]         ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
01f6e7fc: cmp    dword ptr [rcx + 0xe0], 0
01f6e803: jne    0x181f6e80a
01f6e805: call   0x182f60cf0
01f6e80a: xor    ecx, ecx
01f6e80c: call   0x181f747e0                              ; Rewired.ReInput$$gwsEKLEaxebYwRzbcUfySchfmZldb
01f6e811: jmp    0x181f6e930
01f6e816: lea    rcx, [rip + 0x1d5180b]                   ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
01f6e81d: call   0x182f609d0
01f6e822: cmp    dword ptr [rax + 0xe0], 0
01f6e829: jne    0x181f6e833
01f6e82b: mov    rcx, rax
01f6e82e: call   0x182f60cf0
01f6e833: lea    rcx, [rip + 0x1d431e6]                   ; [0x3cb1a20] str:'ReInput.UpdateEndedEvent'
01f6e83a: call   0x182f609d0
01f6e83f: xor    r8d, r8d
01f6e842: mov    rdx, qword ptr [rsp + 0x80]
01f6e84a: mov    rcx, rax
01f6e84d: call   0x181f6dc40                              ; Rewired.ReInput$$HandleCallbackException
01f6e852: nop    
01f6e853: mov    rcx, qword ptr [rip + 0x1d517ce]         ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
01f6e85a: cmp    dword ptr [rcx + 0xe0], 0
01f6e861: jne    0x181f6e868
01f6e863: call   0x182f60cf0
01f6e868: xor    ecx, ecx
01f6e86a: call   0x181f747e0                              ; Rewired.ReInput$$gwsEKLEaxebYwRzbcUfySchfmZldb
01f6e86f: jmp    0x181f6e930
01f6e874: mov    rax, qword ptr [rip + 0x1d517ad]         ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
01f6e87b: cmp    dword ptr [rax + 0xe0], 0
01f6e882: jne    0x181f6e893
01f6e884: mov    rcx, rax
01f6e887: call   0x182f60cf0
01f6e88c: mov    rax, qword ptr [rip + 0x1d51795]         ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
01f6e893: mov    rax, qword ptr [rax + 0xb8]
01f6e89a: mov    byte ptr [rax + 0x5c], 0
01f6e89e: mov    rax, qword ptr [rip + 0x1d51783]         ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
01f6e8a5: mov    rcx, qword ptr [rax + 0xb8]
01f6e8ac: mov    rcx, qword ptr [rcx + 0x60]
01f6e8b0: test   rcx, rcx
01f6e8b3: je     0x181f6e94b
01f6e8b9: xor    edx, edx
01f6e8bb: call   0x181d493f0                              ; ANZRXrATBankdGzInTJercUkerbn.pOxxRTvbrnDBbbWraQfTTgZmKoxR$$MCGTcxgsoDoMTWyUFbdflumRuCww
01f6e8c0: jmp    0x181f6e689
01f6e8c5: lea    rcx, [rip + 0x1d5175c]                   ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
01f6e8cc: call   0x182f609d0
01f6e8d1: cmp    dword ptr [rax + 0xe0], 0
01f6e8d8: jne    0x181f6e8e2
01f6e8da: mov    rcx, rax
01f6e8dd: call   0x182f60cf0
01f6e8e2: lea    rcx, [rip + 0x1d431ef]                   ; [0x3cb1ad8] str:'ReInput.UpdateStartedEvent'
01f6e8e9: call   0x182f609d0
01f6e8ee: xor    r8d, r8d
01f6e8f1: mov    rdx, qword ptr [rsp + 0x80]
01f6e8f9: mov    rcx, rax
01f6e8fc: call   0x181f6dc40                              ; Rewired.ReInput$$HandleCallbackException
01f6e901: mov    ebx, dword ptr [rsp + 0x70]
01f6e905: jmp    0x181f6e6eb
01f6e90a: mov    rcx, qword ptr [rip + 0x1d51717]         ; [0x3cc0028] meta:Rewired.ReInput_TypeInfo
01f6e911: cmp    dword ptr [rcx + 0xe0], 0
01f6e918: jne    0x181f6e91f
01f6e91a: call   0x182f60cf0
01f6e91f: xor    ecx, ecx
01f6e921: call   0x181f747e0                              ; Rewired.ReInput$$gwsEKLEaxebYwRzbcUfySchfmZldb
01f6e926: mov    rcx, qword ptr [rsp + 0x48]
01f6e92b: test   rcx, rcx
01f6e92e: jne    0x181f6e965
01f6e930: add    rsp, 0x60
01f6e934: pop    rbx
01f6e935: ret    
01f6e936: call   0x182f60c50
01f6e93b: nop    
01f6e93c: call   0x182f60c50
01f6e941: call   0x182f60c50
01f6e946: call   0x182f60c50
01f6e94b: call   0x182f60c50
01f6e950: call   0x182f60c50
01f6e955: call   0x182f60c50
01f6e95a: call   0x182f60c50
01f6e95f: call   0x182f60c50
01f6e964: nop    
01f6e965: call   0x182f60ce0
01f6e96a: int3   
01f6e96b: int3   
