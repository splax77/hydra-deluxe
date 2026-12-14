020c6840: test   ecx, ecx
020c6842: je     0x1820c685f
020c6844: sub    ecx, 1
020c6847: je     0x1820c685c
020c6849: sub    ecx, 1
020c684c: je     0x1820c6859
020c684e: cmp    ecx, 1
020c6851: je     0x1820c6856
020c6853: mov    al, 0xff
020c6855: ret    
020c6856: mov    al, 3
020c6858: ret    
020c6859: mov    al, 2
020c685b: ret    
020c685c: mov    al, 1
020c685e: ret    
020c685f: xor    al, al
020c6861: ret    
020c6862: int3   
