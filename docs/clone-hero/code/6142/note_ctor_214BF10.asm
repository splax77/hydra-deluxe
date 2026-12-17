214BF10: mov qword [rsp+8],rbx
214BF15: push rdi
214BF16: sub rsp,40h
214BF1A: movaps xmmword [rsp+30h],xmm6
214BF1F: xor edx,edx
214BF21: movaps xmmword [rsp+20h],xmm7
214BF26: movzx ebx,r9w
214BF2A: movaps xmm7,xmm2
214BF2D: mov dword [rcx+50h],0FFFFFFFFh
214BF34: movaps xmm6,xmm1
214BF37: mov rdi,rcx
214BF3A: call 80006D60
214BF3F: mov eax,dword [rsp+70h]
214BF43: xorps xmm0,xmm0
214BF46: movsd mmword [rdi+30h],xmm7
214BF4B: subsd xmm7,xmm6
214BF4F: mov dword [rdi+7Ch],eax
214BF52: mov rax,qword [rsp+78h]
214BF57: mov qword [rdi+40h],rax
214BF5B: mov rax,qword [rsp+80h]
214BF63: cvtsd2ss xmm0,xmm7
214BF67: mov word [rdi+80h],bx
214BF6E: mov rbx,qword [rsp+50h]
214BF73: mov qword [rdi+48h],rax
214BF77: mov qword [rdi+60h],rax
214BF7B: movaps xmm7,xmmword [rsp+20h]
214BF80: movsd mmword [rdi+28h],xmm6
214BF85: movaps xmm6,xmmword [rsp+30h]
214BF8A: movss dword [rdi+38h],xmm0
214BF8F: add rsp,40h
214BF93: pop rdi
214BF94: ret
