01ecff20: push   rbx
01ecff22: sub    rsp, 0x20
01ecff26: cmp    byte ptr [rip + 0x2046bbb], 0            ; [0x3f16ae8] (bss)
01ecff2d: mov    rbx, rcx
01ecff30: jne    0x181ecff45
01ecff32: lea    rcx, [rip + 0x1e23adf]                   ; [0x3cf3a18] meta:VoheiydCIUDtmaKfEQYRZBpvhuPMb_TypeInfo
01ecff39: call   0x182f609b0
01ecff3e: mov    byte ptr [rip + 0x2046ba3], 1            ; [0x3f16ae8] (bss)
01ecff45: cmp    byte ptr [rbx + 0x99], 0
01ecff4c: je     0x181ecfff5
01ecff52: mov    rax, qword ptr [rbx + 0x30]
01ecff56: test   rax, rax
01ecff59: je     0x181ecfffd
01ecff5f: mov    rcx, qword ptr [rax + 0x28]
01ecff63: test   rcx, rcx
01ecff66: je     0x181ecfffd
01ecff6c: cmp    qword ptr [rcx + 0xa0], 0
01ecff74: je     0x181ecffe6
01ecff76: mov    rax, qword ptr [rcx + 0xa0]
01ecff7d: cmp    byte ptr [rax + 0x10], 0
01ecff81: jne    0x181ecffde
01ecff83: mov    rax, qword ptr [rip + 0x1e23a8e]         ; [0x3cf3a18] meta:VoheiydCIUDtmaKfEQYRZBpvhuPMb_TypeInfo
01ecff8a: cmp    dword ptr [rax + 0xe0], 0
01ecff91: jne    0x181ecffa2
01ecff93: mov    rcx, rax
01ecff96: call   0x182f60cf0
01ecff9b: mov    rax, qword ptr [rip + 0x1e23a76]         ; [0x3cf3a18] meta:VoheiydCIUDtmaKfEQYRZBpvhuPMb_TypeInfo
01ecffa2: mov    rax, qword ptr [rax + 0xb8]
01ecffa9: mov    rcx, qword ptr [rax]
01ecffac: test   rcx, rcx
01ecffaf: je     0x181ecfffd
01ecffb1: cmp    byte ptr [rcx + 0xfc], 0
01ecffb8: je     0x181ecfff5
01ecffba: mov    rax, qword ptr [rbx + 0x30]
01ecffbe: test   rax, rax
01ecffc1: je     0x181ecfffd
01ecffc3: mov    rax, qword ptr [rax + 0x28]
01ecffc7: test   rax, rax
01ecffca: je     0x181ecfffd
01ecffcc: mov    rax, qword ptr [rax + 0xa8]
01ecffd3: test   rax, rax
01ecffd6: je     0x181ecfffd
01ecffd8: cmp    byte ptr [rax + 0x10], 0
01ecffdc: je     0x181ecfff5
01ecffde: mov    al, 1
01ecffe0: add    rsp, 0x20
01ecffe4: pop    rbx
01ecffe5: ret    
01ecffe6: xor    edx, edx
01ecffe8: mov    rcx, rbx
01ecffeb: add    rsp, 0x20
01ecffef: pop    rbx
01ecfff0: jmp    0x181ed2970                              ; VoheiydCIUDtmaKfEQYRZBpvhuPMb$$uKqOqoTaveLZYYFZhiNTdMeHdxye
01ecfff5: xor    al, al
01ecfff7: add    rsp, 0x20
01ecfffb: pop    rbx
01ecfffc: ret    
01ecfffd: call   0x182f60c50
01ed0002: int3   
01ed0003: int3   
