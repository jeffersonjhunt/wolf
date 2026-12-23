/*
 * wl_asm.S: id's WL_ASM.ASM ("JABHACK.ASM": the 386 check and the patch to Borland's long divide), translated from
 * TASM's IDEAL mode into gcc-ia16's assembler for the golden reference build (spikes/golden/README.md). id's
 * comments are kept; anything that had to differ is marked "OO-2 reference:".
 *
 * OO-2 reference: id's file is MODEL MEDIUM with no language, and names its procedures _CheckIs386 and _jabhack2
 * itself; C calls them CheckIs386 and jabhack2, which are their names here (gcc-ia16's ELF names have no leading
 * underscore). Both are far, with no arguments.
 */
	.arch i286
	.code16
	.intel_syntax noprefix

	.section .fartext.wl_asm,"ax",@progbits		// CODESEG

//;	Hacked up Juan Jimenez's code a bit to just return 386/not 386
	.global	CheckIs386			// PROC _CheckIs386
	.type	CheckIs386, @function
CheckIs386:

	pushf			// ; Save flag registers, we use them here
	xor	ax,ax		// ; Clear AX and...
	push	ax		// ; ...push it onto the stack
	popf			// ; Pop 0 into flag registers (all bits to 0),
	pushf			// ; attempting to set bits 12-15 of flags to 0's
	pop	ax		// ; Recover the save flags
	and	ax,0x08000	// ; If bits 12-15 of flags are set to
	cmp	ax,0x08000	// ; zero then it's 8088/86 or 80188/186
	jz	not386

	mov	ax,0x07000	// ; Try to set flag bits 12-14 to 1's
	push	ax		// ; Push the test value onto the stack
	popf			// ; Pop it into the flag register
	pushf			// ; Push it back onto the stack
	pop	ax		// ; Pop it into AX for check
	and	ax,0x07000	// ; if bits 12-14 are cleared then
	jz	not386		// ; the chip is an 80286

	mov	ax,1		// ; We now assume it's a 80386 or better
	popf
	retf

not386:
	xor	ax,ax
	popf
	retf
	.size	CheckIs386, .-CheckIs386


/*
 * PROC _jabhack2: id's patches two NOPs over Borland's LDIV@ (its runtime's long divide) so that it uses the 386's
 * divide. OO-2 reference: gcc-ia16's runtime has no LDIV@ and its long divide needs no patch, so jabhack2 keeps
 * only its push and pop of ES. id's body was:
 *	mov	ax,seg LDIV@
 *	mov	es,ax
 *	mov	ax,9090h			;Two NOP's
 *	mov	[WORD FAR es:LDIV@],ax		;Patch over XOR AX,AX
 *	mov	[WORD FAR es:LDIV@+2],ax	;and over JMP SHORT COMMON
 */
	.global	jabhack2
	.type	jabhack2, @function
jabhack2:
	push	es
	pop	es
	retf
	.size	jabhack2, .-jabhack2
