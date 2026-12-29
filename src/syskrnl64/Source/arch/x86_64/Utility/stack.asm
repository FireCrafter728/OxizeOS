[bits 64]
default rel

section .code

; SwitchStackExecute
;
; Input:
; RCX: Address to the top of the stack to switch to
; RDX: Function to execute under the new stack
; R8: Argument 1 to pass to the function
; R9: Argument 2 to pass to the function
; RSP + 0x28: Argument 3 to pass to the function
; RSP + 0x30: Argument 4 to pass to the function
;
; Output:
; RAX: An output 64-bit value returned by the function to be executed
;
; Switches the current stack to a specified one, executes a function under that other stack, and then switches back
global SwitchStackExecute
SwitchStackExecute:
	push rbx ; Using RBX, which we need to save

	; Save the old stack ptr in r10, function addr in r11
	mov r10, rsp
	mov r11, rdx

	; Save argument 3 and 4 into RAX and RDX
	mov rax, [rsp + 0x30]
	mov rbx, [rsp + 0x38]

	; Switch the stack

	mov rsp, rcx

	; Move the args into the correct positions
	mov rcx, r8
	mov rdx, r9
	mov r8, rax
	mov r9, rbx

	; Preserve r10 and r11
	push r11
	push r10

	sub rsp, 32 ; 32-byte shadow space

	call r11 ; This requires the stack to be 16-byte aligned before the call, assume that the input stack is already 16-byte aligned.

	add rsp, 32 ; Remove the shadow space

	; Restore r10 and r11
	pop r10
	pop r11

	; Switch back to the stack in r10

	mov rsp, r10

	; Restore RBX

	pop rbx

	ret ; Return code already in RAX