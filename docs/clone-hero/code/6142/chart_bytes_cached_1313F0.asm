001313f0: mov    qword ptr [rsp + 0x18], rbx
001313f5: mov    qword ptr [rsp + 8], rcx
001313fa: push   rdi
001313fb: sub    rsp, 0xa0
00131402: movaps xmmword ptr [rsp + 0x90], xmm6
0013140a: mov    rdi, rdx
0013140d: mov    rbx, rcx
00131410: cmp    byte ptr [rip + 0x3ddafcb], 0            ; [0x3f0c3e2] (bss)
00131417: jne    0x180131468
00131419: lea    rcx, [rip + 0x3b7de98]                   ; [0x3caf2b8] metamethod:Method$System.Buffers.ArrayPool<byte>.get_Shared()
00131420: call   0x182f609b0
00131425: lea    rcx, [rip + 0x3bd828c]                   ; [0x3d096b8] meta:System.Buffers.ArrayPool<byte>_TypeInfo
0013142c: call   0x182f609b0
00131431: lea    rcx, [rip + 0x3bb4408]                   ; [0x3ce5840] metamethod:Method$System.Collections.Concurrent.ConcurrentDictionary<string, ValueTuple<byte[], int>>.TryAdd()
00131438: call   0x182f609b0
0013143d: lea    rcx, [rip + 0x3bb44bc]                   ; [0x3ce5900] metamethod:Method$System.Collections.Concurrent.ConcurrentDictionary<string, ValueTuple<byte[], int>>.TryGetValue()
00131444: call   0x182f609b0
00131449: lea    rcx, [rip + 0x3b6ef80]                   ; [0x3ca03d0] meta:ˁʴʻʹʵʶʲʺʸˁʾ_TypeInfo
00131450: call   0x182f609b0
00131455: lea    rcx, [rip + 0x3bb5b1c]                   ; [0x3ce6f78] metamethod:Method$System.ValueTuple<byte[], int>..ctor()
0013145c: call   0x182f609b0
00131461: mov    byte ptr [rip + 0x3ddaf7a], 1            ; [0x3f0c3e2] (bss)
00131468: xorps  xmm0, xmm0
0013146b: movups xmmword ptr [rsp + 0x70], xmm0
00131470: mov    qword ptr [rsp + 0xb8], 0
0013147c: xorps  xmm6, xmm6
0013147f: movaps xmmword ptr [rsp + 0x40], xmm6
00131484: movups xmmword ptr [rsp + 0x50], xmm0
00131489: xorps  xmm1, xmm1
0013148c: movups xmmword ptr [rsp + 0x60], xmm1
00131491: mov    rax, qword ptr [rip + 0x3b6ef38]         ; [0x3ca03d0] meta:ˁʴʻʹʵʶʲʺʸˁʾ_TypeInfo
00131498: cmp    dword ptr [rax + 0xe0], 0
0013149f: jne    0x1801314b0
001314a1: mov    rcx, rax
001314a4: call   0x182f60cf0
001314a9: mov    rax, qword ptr [rip + 0x3b6ef20]         ; [0x3ca03d0] meta:ˁʴʻʹʵʶʲʺʸˁʾ_TypeInfo
001314b0: mov    rax, qword ptr [rax + 0xb8]
001314b7: mov    rcx, qword ptr [rax]
001314ba: test   rcx, rcx
001314bd: je     0x18013167f
001314c3: mov    r9, qword ptr [rip + 0x3bb4436]          ; [0x3ce5900] metamethod:Method$System.Collections.Concurrent.ConcurrentDictionary<string, ValueTuple<byte[], int>>.TryGetValue()
001314ca: lea    r8, [rsp + 0x70]
001314cf: mov    rdx, rdi
001314d2: call   0x181316dc0                              ; System.Collections.Concurrent.ConcurrentDictionary<object, ValueTuple<object, int>>$$TryGetValue
001314d7: test   al, al
001314d9: jne    0x180131675
001314df: xor    r8d, r8d
001314e2: lea    rdx, [rsp + 0xb8]
001314ea: mov    rcx, rdi
001314ed: call   0x1803a2e30                              ; ʴʸʼʻʺʺˁʻʴʼʷ$$ʾʻʸʻʴʽʴʾʽʾʴ
001314f2: cmp    qword ptr [rsp + 0xb8], 0
001314fb: je     0x180131656
00131501: mov    qword ptr [rsp + 0x28], 0
0013150a: lea    rcx, [rsp + 0xb8]
00131512: mov    qword ptr [rsp + 0x30], rcx
00131517: test   eax, eax
00131519: jle    0x180131629
0013151f: mov    r9, qword ptr [rip + 0x3bb5a52]          ; [0x3ce6f78] metamethod:Method$System.ValueTuple<byte[], int>..ctor()
00131526: mov    r8d, eax
00131529: mov    rdx, qword ptr [rsp + 0xb8]
00131531: lea    rcx, [rsp + 0x50]
00131536: call   0x1807fccf0                              ; Microsoft.Extensions.Logging.LoggerMessage.LogValues<Int32Enum>$$.ctor
0013153b: mov    rax, qword ptr [rip + 0x3b6ee8e]         ; [0x3ca03d0] meta:ˁʴʻʹʵʶʲʺʸˁʾ_TypeInfo
00131542: cmp    dword ptr [rax + 0xe0], 0
00131549: jne    0x18013155a
0013154b: mov    rcx, rax
0013154e: call   0x182f60cf0
00131553: mov    rax, qword ptr [rip + 0x3b6ee76]         ; [0x3ca03d0] meta:ˁʴʻʹʵʶʲʺʸˁʾ_TypeInfo
0013155a: mov    rax, qword ptr [rax + 0xb8]
00131561: mov    rcx, qword ptr [rax]
00131564: test   rcx, rcx
00131567: je     0x18013168b
0013156d: movaps xmm0, xmmword ptr [rsp + 0x50]
00131572: movdqa xmmword ptr [rsp + 0x80], xmm0
0013157b: mov    r9, qword ptr [rip + 0x3bb42be]          ; [0x3ce5840] metamethod:Method$System.Collections.Concurrent.ConcurrentDictionary<string, ValueTuple<byte[], int>>.TryAdd()
00131582: lea    r8, [rsp + 0x80]
0013158a: mov    rdx, rdi
0013158d: call   0x181315c10                              ; System.Collections.Concurrent.ConcurrentDictionary<object, ValueTuple<object, int>>$$TryAdd
00131592: test   al, al
00131594: jne    0x180131607
00131596: mov    rax, qword ptr [rip + 0x3b6ee33]         ; [0x3ca03d0] meta:ˁʴʻʹʵʶʲʺʸˁʾ_TypeInfo
0013159d: cmp    dword ptr [rax + 0xe0], 0
001315a4: jne    0x1801315b5
001315a6: mov    rcx, rax
001315a9: call   0x182f60cf0
001315ae: mov    rax, qword ptr [rip + 0x3b6ee1b]         ; [0x3ca03d0] meta:ˁʴʻʹʵʶʲʺʸˁʾ_TypeInfo
001315b5: mov    rax, qword ptr [rax + 0xb8]
001315bc: mov    rcx, qword ptr [rax]
001315bf: test   rcx, rcx
001315c2: je     0x180131685
001315c8: mov    r9, qword ptr [rip + 0x3bb4331]          ; [0x3ce5900] metamethod:Method$System.Collections.Concurrent.ConcurrentDictionary<string, ValueTuple<byte[], int>>.TryGetValue()
001315cf: lea    r8, [rsp + 0x60]
001315d4: mov    rdx, rdi
001315d7: call   0x181316dc0                              ; System.Collections.Concurrent.ConcurrentDictionary<object, ValueTuple<object, int>>$$TryGetValue
001315dc: test   al, al
001315de: jne    0x1801315f1
001315e0: movaps xmmword ptr [rsp + 0x40], xmm6
001315e5: lea    rcx, [rsp + 0x30]
001315ea: call   0x18011db90
001315ef: jmp    0x180131656
001315f1: movaps xmm6, xmmword ptr [rsp + 0x60]
001315f6: movaps xmmword ptr [rsp + 0x40], xmm6
001315fb: lea    rcx, [rsp + 0x30]
00131600: call   0x18011db90
00131605: jmp    0x180131656
00131607: mov    qword ptr [rsp + 0xb8], 0
00131613: movaps xmm6, xmmword ptr [rsp + 0x50]
00131618: movaps xmmword ptr [rsp + 0x40], xmm6
0013161d: lea    rcx, [rsp + 0x30]
00131622: call   0x18011db90
00131627: jmp    0x180131656
00131629: lea    rcx, [rsp + 0x30]
0013162e: call   0x18011db90
00131633: jmp    0x180131656
00131635: lea    rcx, [rsp + 0x30]
0013163a: call   0x18011db90
0013163f: mov    rcx, qword ptr [rsp + 0x28]
00131644: test   rcx, rcx
00131647: jne    0x180131691
00131649: mov    rbx, qword ptr [rsp + 0xb0]
00131651: movaps xmm6, xmmword ptr [rsp + 0x40]
00131656: movups xmmword ptr [rbx], xmm6
00131659: mov    rax, rbx
0013165c: mov    rbx, qword ptr [rsp + 0xc0]
00131664: movaps xmm6, xmmword ptr [rsp + 0x90]
0013166c: add    rsp, 0xa0
00131673: pop    rdi
00131674: ret    
00131675: movups xmm0, xmmword ptr [rsp + 0x70]
0013167a: movups xmmword ptr [rbx], xmm0
0013167d: jmp    0x180131659
0013167f: call   0x182f60c50
00131684: nop    
00131685: call   0x182f60c50
0013168a: nop    
0013168b: call   0x182f60c50
00131690: nop    
00131691: call   0x182f60ce0
00131696: int3   
00131697: int3   
