/*
 * id_vh_a.S: id's ID_VH_A.ASM (VH_UpdateScreen), translated instruction for instruction from TASM's IDEAL mode
 * into gcc-ia16's assembler for the golden reference build (spikes/golden/README.md). id's comments are kept;
 * anything that had to differ is marked "OO-2 reference:".
 *
 * OO-2 reference: TASM's MODEL MEDIUM,C made VH_UpdateScreen a far procedure named _VH_UpdateScreen; gcc-ia16's
 * ELF names have no leading underscore. TASM's REPT 16 is written out.
 */
	.arch i286
	.code16
	.intel_syntax noprefix

// INCLUDE 'ID_VL.EQU' (the values this file uses)
	SC_INDEX	=	0x03C4
	SC_MAPMASK	=	2
	GC_INDEX	=	0x03CE
	GC_MODE		=	5

	SCREENSEG	=	0x0a000

	UPDATEWIDE	=	20
	UPDATEHIGH	=	13

/* DATASEG, from C (near, in DGROUP): unsigned bufferofs, displayofs, ylookup[], linewidth, blockstarts[];
 * byte update[]. */

	.section .fartext.id_vh_a,"ax",@progbits	// CODESEG


//;=================
//;
//; VH_UpdateScreen
//;
//;=================

	.global	VH_UpdateScreen			// PROC VH_UpdateScreen, USES si,di (no arguments: no frame)
	.type	VH_UpdateScreen, @function
VH_UpdateScreen:
	push	si
	push	di

	mov	dx,SC_INDEX
	mov	ax,SC_MAPMASK+15*256
	out	dx,ax

	mov	dx,GC_INDEX
	mov	al,GC_MODE
	out	dx,al

	inc	dx
	in	al,dx
	and	al,252
	or	al,1
	out	dx,al

	mov	bx,UPDATEWIDE*UPDATEHIGH-1		// ; bx is the tile number
	mov	dx,WORD PTR [linewidth]

//;
//; see if the tile needs to be copied
//;
.Lchecktile:
	test	BYTE PTR [update+bx],1
	jnz	.Lcopytile
.Lnext:
	dec	bx
	jns	.Lchecktile

//;
//; done
//;
	mov	dx,GC_INDEX+1
	in	al,dx
	and	al,~3					// NOT 3
	or	al,0
	out	dx,al
	pop	di					// ret: TASM's epilogue for USES si,di
	pop	si
	retf

//;
//; copy a tile
//;
.Lcopytile:
	mov	BYTE PTR [update+bx],0
	shl	bx,1
	mov	si,WORD PTR [blockstarts+bx]
	shr	bx,1
	mov	di,si
	add	si,WORD PTR [bufferofs]
	add	di,WORD PTR [displayofs]

	mov	ax,SCREENSEG
	mov	ds,ax

// REPT 16
	mov	al,BYTE PTR [si]
	mov	BYTE PTR [di],al
	mov	al,BYTE PTR [si+1]
	mov	BYTE PTR [di+1],al
	mov	al,BYTE PTR [si+2]
	mov	BYTE PTR [di+2],al
	mov	al,BYTE PTR [si+3]
	mov	BYTE PTR [di+3],al
	add	si,dx
	add	di,dx
	mov	al,BYTE PTR [si]
	mov	BYTE PTR [di],al
	mov	al,BYTE PTR [si+1]
	mov	BYTE PTR [di+1],al
	mov	al,BYTE PTR [si+2]
	mov	BYTE PTR [di+2],al
	mov	al,BYTE PTR [si+3]
	mov	BYTE PTR [di+3],al
	add	si,dx
	add	di,dx
	mov	al,BYTE PTR [si]
	mov	BYTE PTR [di],al
	mov	al,BYTE PTR [si+1]
	mov	BYTE PTR [di+1],al
	mov	al,BYTE PTR [si+2]
	mov	BYTE PTR [di+2],al
	mov	al,BYTE PTR [si+3]
	mov	BYTE PTR [di+3],al
	add	si,dx
	add	di,dx
	mov	al,BYTE PTR [si]
	mov	BYTE PTR [di],al
	mov	al,BYTE PTR [si+1]
	mov	BYTE PTR [di+1],al
	mov	al,BYTE PTR [si+2]
	mov	BYTE PTR [di+2],al
	mov	al,BYTE PTR [si+3]
	mov	BYTE PTR [di+3],al
	add	si,dx
	add	di,dx
	mov	al,BYTE PTR [si]
	mov	BYTE PTR [di],al
	mov	al,BYTE PTR [si+1]
	mov	BYTE PTR [di+1],al
	mov	al,BYTE PTR [si+2]
	mov	BYTE PTR [di+2],al
	mov	al,BYTE PTR [si+3]
	mov	BYTE PTR [di+3],al
	add	si,dx
	add	di,dx
	mov	al,BYTE PTR [si]
	mov	BYTE PTR [di],al
	mov	al,BYTE PTR [si+1]
	mov	BYTE PTR [di+1],al
	mov	al,BYTE PTR [si+2]
	mov	BYTE PTR [di+2],al
	mov	al,BYTE PTR [si+3]
	mov	BYTE PTR [di+3],al
	add	si,dx
	add	di,dx
	mov	al,BYTE PTR [si]
	mov	BYTE PTR [di],al
	mov	al,BYTE PTR [si+1]
	mov	BYTE PTR [di+1],al
	mov	al,BYTE PTR [si+2]
	mov	BYTE PTR [di+2],al
	mov	al,BYTE PTR [si+3]
	mov	BYTE PTR [di+3],al
	add	si,dx
	add	di,dx
	mov	al,BYTE PTR [si]
	mov	BYTE PTR [di],al
	mov	al,BYTE PTR [si+1]
	mov	BYTE PTR [di+1],al
	mov	al,BYTE PTR [si+2]
	mov	BYTE PTR [di+2],al
	mov	al,BYTE PTR [si+3]
	mov	BYTE PTR [di+3],al
	add	si,dx
	add	di,dx
	mov	al,BYTE PTR [si]
	mov	BYTE PTR [di],al
	mov	al,BYTE PTR [si+1]
	mov	BYTE PTR [di+1],al
	mov	al,BYTE PTR [si+2]
	mov	BYTE PTR [di+2],al
	mov	al,BYTE PTR [si+3]
	mov	BYTE PTR [di+3],al
	add	si,dx
	add	di,dx
	mov	al,BYTE PTR [si]
	mov	BYTE PTR [di],al
	mov	al,BYTE PTR [si+1]
	mov	BYTE PTR [di+1],al
	mov	al,BYTE PTR [si+2]
	mov	BYTE PTR [di+2],al
	mov	al,BYTE PTR [si+3]
	mov	BYTE PTR [di+3],al
	add	si,dx
	add	di,dx
	mov	al,BYTE PTR [si]
	mov	BYTE PTR [di],al
	mov	al,BYTE PTR [si+1]
	mov	BYTE PTR [di+1],al
	mov	al,BYTE PTR [si+2]
	mov	BYTE PTR [di+2],al
	mov	al,BYTE PTR [si+3]
	mov	BYTE PTR [di+3],al
	add	si,dx
	add	di,dx
	mov	al,BYTE PTR [si]
	mov	BYTE PTR [di],al
	mov	al,BYTE PTR [si+1]
	mov	BYTE PTR [di+1],al
	mov	al,BYTE PTR [si+2]
	mov	BYTE PTR [di+2],al
	mov	al,BYTE PTR [si+3]
	mov	BYTE PTR [di+3],al
	add	si,dx
	add	di,dx
	mov	al,BYTE PTR [si]
	mov	BYTE PTR [di],al
	mov	al,BYTE PTR [si+1]
	mov	BYTE PTR [di+1],al
	mov	al,BYTE PTR [si+2]
	mov	BYTE PTR [di+2],al
	mov	al,BYTE PTR [si+3]
	mov	BYTE PTR [di+3],al
	add	si,dx
	add	di,dx
	mov	al,BYTE PTR [si]
	mov	BYTE PTR [di],al
	mov	al,BYTE PTR [si+1]
	mov	BYTE PTR [di+1],al
	mov	al,BYTE PTR [si+2]
	mov	BYTE PTR [di+2],al
	mov	al,BYTE PTR [si+3]
	mov	BYTE PTR [di+3],al
	add	si,dx
	add	di,dx
	mov	al,BYTE PTR [si]
	mov	BYTE PTR [di],al
	mov	al,BYTE PTR [si+1]
	mov	BYTE PTR [di+1],al
	mov	al,BYTE PTR [si+2]
	mov	BYTE PTR [di+2],al
	mov	al,BYTE PTR [si+3]
	mov	BYTE PTR [di+3],al
	add	si,dx
	add	di,dx
	mov	al,BYTE PTR [si]
	mov	BYTE PTR [di],al
	mov	al,BYTE PTR [si+1]
	mov	BYTE PTR [di+1],al
	mov	al,BYTE PTR [si+2]
	mov	BYTE PTR [di+2],al
	mov	al,BYTE PTR [si+3]
	mov	BYTE PTR [di+3],al
	add	si,dx
	add	di,dx
// ENDM

	mov	ax,ss
	mov	ds,ax
	jmp	.Lnext
	.size	VH_UpdateScreen, .-VH_UpdateScreen
