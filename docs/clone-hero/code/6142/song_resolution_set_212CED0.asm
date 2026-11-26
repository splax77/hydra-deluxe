0212ced0: unpcklpd xmm1, xmm1
0212ced4: sub    rsp, 0x28
0212ced8: movsd  xmm0, qword ptr [rip + 0x10138b8]        ; [0x3140798] dbl=1277.0 q=0x4093f40000000000
0212cee0: comisd xmm0, xmm1
0212cee4: jae    0x18212cf33
0212cee6: movabs rdx, 0x7fffffffffffffff
0212cef0: movq   rax, xmm1
0212cef5: and    rax, rdx
0212cef8: movabs rdx, 0x7ff0000000000000
0212cf02: cmp    rax, rdx
0212cf05: jae    0x18212cf33
0212cf07: mov    rax, qword ptr [rcx + 0xc8]
0212cf0e: movups xmmword ptr [rcx + 0xb0], xmm1
0212cf15: test   rax, rax
0212cf18: je     0x18212cf85
0212cf1a: movss  xmm0, dword ptr [rax + 0x14]
0212cf1f: cvtps2pd xmm0, xmm0
0212cf22: mulsd  xmm0, xmm1
0212cf26: movsd  qword ptr [rcx + 0xb0], xmm0
0212cf2e: add    rsp, 0x28
0212cf32: ret    
0212cf33: lea    rcx, [rip + 0x1b895a6]                   ; [0x3cb64e0] meta:System.ArgumentException_TypeInfo
0212cf3a: mov    qword ptr [rsp + 0x20], rbx
0212cf3f: call   0x182f609d0
0212cf44: mov    rcx, rax
0212cf47: call   0x182f60c00
0212cf4c: lea    rcx, [rip + 0x1b9c2fd]                   ; [0x3cc9250] str:'striker_cover_red'
0212cf53: mov    rbx, rax
0212cf56: call   0x182f609d0
0212cf5b: mov    rdx, rax
0212cf5e: xor    r8d, r8d
0212cf61: mov    rcx, rbx
0212cf64: call   0x181a8b6d0                              ; System.ArgumentException$$.ctor
0212cf69: lea    rcx, [rip + 0x1b72738]                   ; [0x3c9f6a8] metamethod:Method$ˁʿʺʲʲʹˀʴʾʻʻ.ʸʳʽʴʵʽʵʽʶʲʸ()
0212cf70: call   0x182f609d0
0212cf75: mov    rdx, rax
0212cf78: mov    rcx, rbx
0212cf7b: call   0x182f60c10
0212cf80: mov    rbx, qword ptr [rsp + 0x20]
0212cf85: call   0x182f60c50
0212cf8a: int3   
0212cf8b: int3   
