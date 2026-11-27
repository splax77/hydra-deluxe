020fc610: mov    edx, dword ptr [rcx]
020fc612: mov    dword ptr [rcx + 4], edx
020fc615: lea    eax, [rdx - 1]
020fc618: and    dword ptr [rcx], eax
020fc61a: jne    0x1820fc622
020fc61c: test   edx, edx
020fc61e: setne  al
020fc621: ret    
020fc622: mov    al, 1
020fc624: ret    
020fc625: int3   
