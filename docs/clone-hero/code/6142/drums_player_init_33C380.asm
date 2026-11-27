0033c380: push   rbx
0033c382: sub    rsp, 0x20
0033c386: xor    edx, edx
0033c388: mov    rbx, rcx
0033c38b: call   0x180209c70                              ; BasePlayer$$ʾˀʵʾʾʻʷʿʴʾˁ
0033c390: mov    rcx, qword ptr [rbx + 0x88]
0033c397: test   rcx, rcx
0033c39a: je     0x18033c3af
0033c39c: xor    edx, edx
0033c39e: call   0x180337920                              ; ˁʻʽʷʽʻʾʵʷˀʶ$$ʷʹʸʲʸʸʿʲʷʻʺ
0033c3a3: mov    byte ptr [rbx + 0x218], al
0033c3a9: add    rsp, 0x20
0033c3ad: pop    rbx
0033c3ae: ret    
0033c3af: call   0x182f60c50
0033c3b4: int3   
0033c3b5: int3   
