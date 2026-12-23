/*
 * id_us_a.S: id's ID_US_A.ASM (John Carmack's table-driven random number generator), translated instruction for
 * instruction from TASM's IDEAL mode into gcc-ia16's assembler for the golden reference build
 * (spikes/golden/README.md). id's comments are kept; anything that had to differ is marked "OO-2 reference:".
 *
 * OO-2 reference: TASM's MODEL MEDIUM,C made these far procedures named _US_InitRndT and _US_RndT; gcc-ia16's ELF
 * names have no leading underscore.
 */
	.arch i286
	.code16
	.intel_syntax noprefix

//;============================================================================
//;
//;                           RANDOM ROUTINES
//;
//;============================================================================

	.section .fardata.id_us_a,"aw",@progbits	// FARDATA

/* OO-2 reference: rndindex is made public (id's is private to this file) so that the golden reference can print
 * the random index in its checksum each tic. Nothing else changes. C: extern unsigned far rndindex; */
	.global	rndindex
	.balign	2
rndindex:	.word	0			// rndindex dw ?

	.global	rndtable			// PUBLIC rndtable (C: extern byte far rndtable[256];)
rndtable:
	.byte	  0,   8, 109, 220, 222, 241, 149, 107,  75, 248, 254, 140,  16,  66
	.byte	 74,  21, 211,  47,  80, 242, 154,  27, 205, 128, 161,  89,  77,  36
	.byte	 95, 110,  85,  48, 212, 140, 211, 249,  22,  79, 200,  50,  28, 188
	.byte	 52, 140, 202, 120,  68, 145,  62,  70, 184, 190,  91, 197, 152, 224
	.byte	149, 104,  25, 178, 252, 182, 202, 182, 141, 197,   4,  81, 181, 242
	.byte	145,  42,  39, 227, 156, 198, 225, 193, 219,  93, 122, 175, 249,   0
	.byte	175, 143,  70, 239,  46, 246, 163,  53, 163, 109, 168, 135,   2, 235
	.byte	 25,  92,  20, 145, 138,  77,  69, 166,  78, 176, 173, 212, 166, 113
	.byte	 94, 161,  41,  50, 239,  49, 111, 164,  70,  60,   2,  37, 171,  75
	.byte	136, 156,  11,  56,  42, 146, 138, 229,  73, 146,  77,  61,  98, 196
	.byte	135, 106,  63, 197, 195,  86,  96, 203, 113, 101, 170, 247, 181, 113
	.byte	 80, 250, 108,   7, 255, 237, 129, 226,  79, 107, 112, 166, 103, 241
	.byte	 24, 223, 239, 120, 198,  58,  60,  82, 128,   3, 184,  66, 143, 224
	.byte	145, 224,  81, 206, 163,  45,  63,  90, 168, 114,  59,  33, 159,  95
	.byte	 28, 139, 123,  98, 125, 196,  15,  70, 194, 253,  54,  14, 109, 226
	.byte	 71,  17, 161,  93, 186,  87, 244, 138,  20,  52, 123, 251,  26,  36
	.byte	 17,  46,  52, 231, 232,  76,  31, 221,  84,  37, 216, 165, 212, 106
	.byte	197, 242,  98,  43,  39, 175, 254, 145, 190,  84, 118, 222, 187, 136
	.byte	120, 163, 236, 249

	.section .fartext.id_us_a,"ax",@progbits	// CODESEG

LastRnd:	.word	0			// LastRnd dw ? (unused, as in id's)

//;=================================================
//;
//; void US_InitRndT (boolean randomize)
//; Init table based RND generator
//; if randomize is false, the counter is set to 0
//;
//;=================================================

	.global	US_InitRndT			// PROC US_InitRndT randomize:word, uses si,di
	.type	US_InitRndT, @function
US_InitRndT:
	push	bp				// TASM's frame for the argument
	mov	bp,sp
	push	si				// uses si,di
	push	di
	push	es				// OO-2 reference: ES is callee-saved in gcc-ia16's convention (Borland's let a routine change it)

	.att_syntax prefix
	movw	$rndtable@OZSEG16, %ax		// mov ax,SEG rndtable
	.intel_syntax noprefix
	mov	es,ax

	mov	ax,WORD PTR [bp+6]		// mov ax,[randomize]
	or	ax,ax
	jne	.Ltimeit			// ;if randomize is true, really random

	mov	dx,0				// ;set to a definite value
	jmp	.Lsetit

.Ltimeit:
	mov	ah,0x2c
	int	0x21				// ;GetSystemTime
	and	dx,0x0ff

.Lsetit:
	mov	WORD PTR es:[rndindex],dx
	pop	es
	pop	di				// ret: TASM's epilogue for uses si,di and the frame
	pop	si
	pop	bp
	retf
	.size	US_InitRndT, .-US_InitRndT

//;=================================================
//;
//; int US_RndT (void)
//; Return a random # between 0-255
//; Exit : AX = value
//;
//;=================================================
	.global	US_RndT				// PROC US_RndT (no arguments: TASM makes no frame)
	.type	US_RndT, @function
US_RndT:
	push	es				// OO-2 reference: ES is callee-saved in gcc-ia16's convention (Borland's let a routine change it)
	.att_syntax prefix
	movw	$rndtable@OZSEG16, %ax		// mov ax,SEG rndtable
	.intel_syntax noprefix
	mov	es,ax
	mov	bx,WORD PTR es:[rndindex]
	inc	bx
	and	bx,0x0ff
	mov	WORD PTR es:[rndindex],bx
	mov	al,BYTE PTR es:[rndtable+bx]
	xor	ah,ah
	pop	es
	retf
	.size	US_RndT, .-US_RndT
