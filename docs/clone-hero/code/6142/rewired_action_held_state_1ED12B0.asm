01ed12b0: push   rbx
01ed12b2: sub    rsp, 0x20
01ed12b6: cmp    byte ptr [rip + 0x204582a], 0            ; [0x3f16ae7] (bss)
01ed12bd: mov    rbx, rcx
01ed12c0: jne    0x181ed12d5
01ed12c2: lea    rcx, [rip + 0x1e2274f]                   ; [0x3cf3a18] meta:VoheiydCIUDtmaKfEQYRZBpvhuPMb_TypeInfo
01ed12c9: call   0x182f609b0
01ed12ce: mov    byte ptr [rip + 0x2045812], 1            ; [0x3f16ae7] (bss)
01ed12d5: cmp    byte ptr [rbx + 0x99], 0
01ed12dc: je     0x181ed1364
01ed12e2: mov    rax, qword ptr [rip + 0x1e2272f]         ; [0x3cf3a18] meta:VoheiydCIUDtmaKfEQYRZBpvhuPMb_TypeInfo
01ed12e9: cmp    dword ptr [rax + 0xe0], 0
01ed12f0: jne    0x181ed1301
01ed12f2: mov    rcx, rax
01ed12f5: call   0x182f60cf0
01ed12fa: mov    rax, qword ptr [rip + 0x1e22717]         ; [0x3cf3a18] meta:VoheiydCIUDtmaKfEQYRZBpvhuPMb_TypeInfo
01ed1301: mov    rax, qword ptr [rax + 0xb8]
01ed1308: mov    rcx, qword ptr [rax]
01ed130b: test   rcx, rcx
01ed130e: je     0x181ed136c
01ed1310: mov    rax, qword ptr [rbx + 0x30]
01ed1314: test   rax, rax
01ed1317: je     0x181ed136c
01ed1319: cmp    byte ptr [rcx + 0xfc], 0
01ed1320: je     0x181ed134f
01ed1322: mov    rcx, qword ptr [rax + 0x28]
01ed1326: test   rcx, rcx
01ed1329: je     0x181ed136c
01ed132b: test   byte ptr [rcx + 0x30], 1
01ed132f: je     0x181ed1339
01ed1331: mov    al, 1
01ed1333: add    rsp, 0x20
01ed1337: pop    rbx
01ed1338: ret    
01ed1339: cmp    byte ptr [rbx + 0x99], 0
01ed1340: je     0x181ed1364
01ed1342: test   byte ptr [rcx + 0x38], 1
01ed1346: seta   al
01ed1349: add    rsp, 0x20
01ed134d: pop    rbx
01ed134e: ret    
01ed134f: mov    rax, qword ptr [rax + 0x28]
01ed1353: test   rax, rax
01ed1356: je     0x181ed136c
01ed1358: movzx  eax, byte ptr [rax + 0x30]
01ed135c: and    al, 1
01ed135e: add    rsp, 0x20
01ed1362: pop    rbx
01ed1363: ret    
01ed1364: xor    al, al
01ed1366: add    rsp, 0x20
01ed136a: pop    rbx
01ed136b: ret    
01ed136c: call   0x182f60c50
01ed1371: int3   
01ed1372: int3   
