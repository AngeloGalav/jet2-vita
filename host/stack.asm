; HostCallOnStack(top, routine, parameter, result): runs routine(parameter) on the stack ending at top and stores what
; it returns (x64, ml64). For the game's threads, whose stacks are the game's memory (host/lowmem.cpp).

PUBLIC HostCallOnStack

.code

HostCallOnStack PROC FRAME
	push rbp
	.pushreg rbp
	push rbx
	.pushreg rbx
	mov rbp, rsp
	.setframe rbp, 0
	.endprolog
	mov rbx, r9
	mov rsp, rcx
	and rsp, -16
	sub rsp, 32
	mov rcx, r8
	call rdx
	mov dword ptr [rbx], eax
	mov rsp, rbp
	pop rbx
	pop rbp
	ret
HostCallOnStack ENDP

END
