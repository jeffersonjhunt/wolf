/*
 * wl_dr_a.S: id's WL_DR_A.ASM (the ray caster, AsmRefresh), translated instruction for instruction from TASM's
 * IDEAL mode into gcc-ia16's assembler for the golden reference build (spikes/golden/README.md). id's labels and
 * comments are kept. Where something had to differ it is marked "OO-2 reference:".
 *
 * OO-2 reference: TASM's MODEL MEDIUM,C made AsmRefresh a far procedure named _AsmRefresh// gcc-ia16's ELF names
 * have no leading underscore. DS = SS = DGROUP, as under Borland's medium model.
 */
	.arch i286
	.code16
	.intel_syntax noprefix

	SCREENSEG	=	0x0a000

	FINEANGLES	=	3600
	DEG90		=	900
	DEG180		=	1800
	DEG270		=	2700
	DEG360		=	3600

	OP_JLE		=	0x07e
	OP_JGE		=	0x07d

/*
 * EXTRN finetangent:DWORD	// far array, starts at offset 0
 *
 * OO-2 reference: id's C declares "long far finetangent[FINEANGLES/4]" (WL_MAIN.C), which gcc-ia16 puts in a far
 * data section whose offset need not be 0. Its segment is taken with finetangent@OZSEG16, and every [es:bx]
 * access to it adds the offset of finetangent: [es:bx+DISP] becomes es:[bx+finetangent+DISP].
 *
 * EXTRN HitHorizWall, HitVertWall, HitHorizDoor, HitVertDoor, HitHorizPWall, HitVertPWall: FAR (C, in WL_DRAW.C)
 *
 * DATASEG (near, in DGROUP): viewwidth, tilemap, spotvis, pixelangle, midangle, angle, focaltx, focalty, viewtx,
 * viewty, viewx, viewy, xpartialup, ypartialup, xpartialdown, ypartialdown, tilehit, pixx, wallheight, xtile, ytile,
 * xtilestep, ytilestep, xintercept, yintercept, xstep, ystep, doorposition, pwallpos
 */

	.section .fartext.wl_dr_a,"ax",@progbits

//-------------------
//
// xpartialbyystep
//
// multiplies long [ystep] (possibly negative), by word [xpartial] (in BX)
//
// returns dx:ax
// trashes bx,cx,di
//
//-------------------

xpartialbyystep:				// PROC xpartialbyystep NEAR
//
// setup
//
	mov	ax,WORD PTR [ystep]
	mov	cx,WORD PTR [ystep+2]
	or	cx,cx               // is ystep negatice?
	jns	.Lxpby_multpos
//
// multiply negative cx:ax by bx
//
	neg	cx
	neg	ax
	sbb	cx,0

	mul	bx					// fraction*fraction
	mov	di,dx				// di is low word of result
	mov	ax,cx				//
	mul	bx					// units*fraction
	add	ax,di
	adc	dx,0

	neg	dx
	neg	ax
	sbb	dx,0
	ret
//
// multiply positive cx:ax by bx
//
	.balign	2				// EVEN
.Lxpby_multpos:
	mul	bx					// fraction*fraction
	mov	di,dx				// di is low word of result
	mov	ax,cx				//
	mul	bx					// units*fraction
	add	ax,di
	adc	dx,0

	ret



//-------------------
//
// ypartialbyxstep
//
// multiplies long [xstep] (possibly negative), by word [ypartial] (in BP)
//
// returns dx:ax
// trashes cx,di,bp
//
//-------------------

ypartialbyxstep:				// PROC ypartialbyxstep NEAR
//
// setup
//
	mov	ax,WORD PTR [xstep]
	mov	cx,WORD PTR [xstep+2]
	or	cx,cx               // is ystep negatice?
	jns	.Lypbx_multpos
//
// multiply negative cx:ax by bx
//
	neg	cx
	neg	ax
	sbb	cx,0

	mul	bp					// fraction*fraction
	mov	di,dx				// di is low word of result
	mov	ax,cx				//
	mul	bp					// units*fraction
	add	ax,di
	adc	dx,0

	neg	dx
	neg	ax
	sbb	dx,0
	ret
//
// multiply positive cx:ax by bx
//
	.balign	2				// EVEN
.Lypbx_multpos:
	mul	bp					// fraction*fraction
	mov	di,dx				// di is low word of result
	mov	ax,cx				//
	mul	bp					// units*fraction
	add	ax,di
	adc	dx,0
	ret


//============================
//
// AsmRefresh
//
//
//============================

	.global	AsmRefresh			// PROC AsmRefresh (far, no arguments: TASM makes no frame)
	.type	AsmRefresh, @function
AsmRefresh:

	push	si
	push	di
	push	bp
	push	es				// OO-2 reference: ES is callee-saved in gcc-ia16's convention (Borland's let a routine change it)

	mov	WORD PTR [pixx],0
//---------------------------------------------------------------------------
//
// Setup to trace a ray through pixx view pixel
//
// CX : angle of the ray through pixx
// ES : points to segment of finetangent array for this block of code
//
// Upon entrance to initialize block
//
// BX : xpartial
// BP : ypartial
//
//---------------------------------------------------------------------------
	.balign	2				// EVEN
pixxloop:
	.att_syntax prefix
	movw	$finetangent@OZSEG16, %ax	// mov ax,SEG finetangent
	.intel_syntax noprefix
	mov	es,ax
	mov	cx,WORD PTR [midangle]		// center of view area
	mov	bx,WORD PTR [pixx]
	shl	bx,1
	add	cx,WORD PTR [pixelangle+bx]	// delta for this pixel
	cmp	cx,0
	jge	not0
//----------
//
// -90 - -1 degree arc
//
//----------
	add	cx,FINEANGLES			// -90 is the same as 270
	jmp	entry360

not0:
	cmp	cx,DEG90
	jge	not90
//----------
//
// 0-89 degree arc
//
//----------
entry90:
	mov	WORD PTR [xtilestep],1		// xtilestep = 1
	mov	WORD PTR [ytilestep],-1		// ytilestep = -1
	mov	BYTE PTR cs:[horizop],OP_JGE	// patch a jge in
	mov	BYTE PTR cs:[vertop],OP_JLE	// patch a jle in
	mov	bx,DEG90-1
	sub	bx,cx
	shl	bx,2
	mov	ax,WORD PTR es:[bx+finetangent]
	mov	dx,WORD PTR es:[bx+finetangent+2]
	mov	WORD PTR [xstep],ax
	mov	WORD PTR [xstep+2],dx		// xstep = finetangent[DEG90-1-angle]
	mov	bx,cx
	shl	bx,2
	mov	ax,WORD PTR es:[bx+finetangent]
	mov	dx,WORD PTR es:[bx+finetangent+2]
	neg	dx
	neg	ax
	sbb	dx,0
	mov	WORD PTR [ystep],ax
	mov	WORD PTR [ystep+2],dx		// ystep = -finetangent[angle]

	mov	bx,WORD PTR [xpartialup]	// xpartial = xpartialup
	mov	bp,WORD PTR [ypartialdown]	// ypartial = ypartialdown
	jmp	initvars

not90:
	cmp	cx,DEG180
	jge	not180
//----------
//
// 90-179 degree arc
//
//----------
	mov	ax,-1
	mov	WORD PTR [xtilestep],ax		// xtilestep = -1
	mov	WORD PTR [ytilestep],ax		// ytilestep = -1
	mov	BYTE PTR cs:[horizop],OP_JLE	// patch a jle in
	mov	BYTE PTR cs:[vertop],OP_JLE	// patch a jle in

	mov	bx,cx
	shl	bx,2
	mov	ax,WORD PTR es:[bx+finetangent-DEG90*4]
	mov	dx,WORD PTR es:[bx+finetangent+2-DEG90*4]
	neg	dx
	neg	ax
	sbb	dx,0
	mov	WORD PTR [xstep],ax
	mov	WORD PTR [xstep+2],dx		// xstep = -finetangent[angle-DEG90]
	mov	bx,DEG180-1
	sub	bx,cx
	shl	bx,2
	mov	ax,WORD PTR es:[bx+finetangent]
	mov	dx,WORD PTR es:[bx+finetangent+2]
	neg	dx
	neg	ax
	sbb	dx,0
	mov	WORD PTR [ystep],ax
	mov	WORD PTR [ystep+2],dx		// ystep = -finetangent[DEG180-1-angle]

	mov	bx,WORD PTR [xpartialdown]	// xpartial = xpartialdown
	mov	bp,WORD PTR [ypartialdown]	// ypartial = ypartialdown
	jmp	initvars

not180:
	cmp	cx,DEG270
	jge	not270
//----------
//
// 180-269 degree arc
//
//----------
	mov	WORD PTR [xtilestep],-1		// xtilestep = -1
	mov	WORD PTR [ytilestep],1		// ytilestep = 1
	mov	BYTE PTR cs:[horizop],OP_JLE	// patch a jle in
	mov	BYTE PTR cs:[vertop],OP_JGE	// patch a jge in

	mov	bx,DEG270-1
	sub	bx,cx
	shl	bx,2
	mov	ax,WORD PTR es:[bx+finetangent]
	mov	dx,WORD PTR es:[bx+finetangent+2]
	neg	dx
	neg	ax
	sbb	dx,0
	mov	WORD PTR [xstep],ax
	mov	WORD PTR [xstep+2],dx		// xstep = -finetangent[DEG270-1-angle]
	mov	bx,cx
	shl	bx,2
	mov	ax,WORD PTR es:[bx+finetangent-DEG180*4]
	mov	dx,WORD PTR es:[bx+finetangent+2-DEG180*4]
	mov	WORD PTR [ystep],ax
	mov	WORD PTR [ystep+2],dx		// ystep = finetangent[angle-DEG180]

	mov	bx,WORD PTR [xpartialdown]	// xpartial = xpartialdown
	mov	bp,WORD PTR [ypartialup]	// ypartial = ypartialup
	jmp	initvars


not270:
	cmp	cx,DEG360
	jge	not360
//----------
//
// 270-359 degree arc
//
//----------
entry360:
	mov	ax,1
	mov	WORD PTR [xtilestep],ax		// xtilestep = 1
	mov	WORD PTR [ytilestep],ax		// ytilestep = 1
	mov	BYTE PTR cs:[horizop],OP_JGE	// patch a jge in
	mov	BYTE PTR cs:[vertop],OP_JGE	// patch a jge in

	mov	bx,cx
	shl	bx,2
	mov	ax,WORD PTR es:[bx+finetangent-DEG270*4]
	mov	dx,WORD PTR es:[bx+finetangent+2-DEG270*4]
	mov	WORD PTR [xstep],ax
	mov	WORD PTR [xstep+2],dx		// xstep = finetangent[angle-DEG270]
	mov	bx,DEG360-1
	sub	bx,cx
	shl	bx,2
	mov	ax,WORD PTR es:[bx+finetangent]
	mov	dx,WORD PTR es:[bx+finetangent+2]
	mov	WORD PTR [ystep],ax
	mov	WORD PTR [ystep+2],dx		// ystep = finetangent[DEG360-1-angle]

	mov	bx,WORD PTR [xpartialup]	// xpartial = xpartialup
	mov	bp,WORD PTR [ypartialup]	// ypartial = ypartialup
	jmp	initvars


not360:
//----------
//
// 360-449 degree arc
//
//----------
	sub	cx,FINEANGLES			// -449 is the same as 89
	jmp	entry90

//---------------------------------------------------------------------------
//
// initialise variables for intersection testing
//
//---------------------------------------------------------------------------
initvars:
	call	xpartialbyystep			// call NEAR xpartialbyystep: xpartial is in BX
	add	ax,WORD PTR [viewy]
	adc	dx,WORD PTR [viewy+2]
	mov	WORD PTR [yintercept],ax
	mov	WORD PTR [yintercept+2],dx

	mov	si,WORD PTR [focaltx]
	add	si,WORD PTR [xtilestep]
	mov	WORD PTR [xtile],si			// xtile = focaltx+xtilestep
	shl	si,6
	add	si,dx						// xspot = (xtile<<6) + yinttile


	call	ypartialbyxstep			// call NEAR ypartialbyxstep: ypartial is in BP
	add	ax,WORD PTR [viewx]
	adc	dx,WORD PTR [viewx+2]
	mov	WORD PTR [xintercept],ax
	mov	cx,dx

	mov	bx,WORD PTR [focalty]
	add	bx,WORD PTR [ytilestep]
	mov	bp,bx						// ytile = focalty+ytilestep
	mov	di,dx
	shl	di,6
	add	di,bx						// yspot = (xinttile<<6) + ytile

	mov	bx,WORD PTR [xtile]
	mov	dx,WORD PTR [yintercept+2]
	mov	ax,SCREENSEG
	mov	es,ax						// faster than mov es,[screenseg]


//---------------------------------------------------------------------------
//
// trace along this angle until we hit a wall
//
// CORE LOOP!
//
// All variables are killed when a wall is hit
//
// AX : scratch
// BX : xtile
// CX : high word of xintercept
// DX : high word of yintercept
// SI : xspot (yinttile<<6)+xtile (index into tilemap and spotvis)
// DI : yspot (xinttile<<6)+ytile (index into tilemap and spotvis)
// BP : ytile
// ES : screenseg
//
//---------------------------------------------------------------------------

//-----------
//
// check intersections with vertical walls
//
//-----------

	.balign	2				// EVEN
vertcheck:
	cmp	dx,bp
vertop:								// 0x7e = jle (ytilestep==-1)
	jle	horizentry					// 0x7d = jge (ytilestep==1)
vertentry:
	test	BYTE PTR [tilemap+si],0x0ff	// tilehit = *((byte *)tilemap+xspot);
	jnz	hitvert
passvert:
	mov	BYTE PTR [spotvis+si],1		// *((byte *)spotvis+xspot) = true;
	add	bx,WORD PTR [xtilestep]		// xtile+=xtilestep
	mov	ax,WORD PTR [ystep]
	add	WORD PTR [yintercept],ax	// yintercept += ystep
	adc	dx,WORD PTR [ystep+2]
	mov	si,bx
	shl	si,6
	add	si,dx						// xspot = (xtile<<6)+yinttile
	jmp	vertcheck

	.balign	2				// EVEN
hitvert:
	mov	al,BYTE PTR [tilemap+si]	// tilehit = *((byte *)tilemap+xspot);
	mov	BYTE PTR [tilehit],al
	or	al,al						// set flags
	jns	notvertdoor
	jmp	vertdoor
notvertdoor:
	mov	WORD PTR [xintercept],0
	mov	WORD PTR [xintercept+2],bx
	mov	WORD PTR [xtile],bx
	mov	WORD PTR [yintercept+2],dx
	mov	WORD PTR [ytile],dx
	.att_syntax prefix
	lcall	$HitVertWall@OZSEG16, $HitVertWall	// call FAR HitVertWall
	.intel_syntax noprefix
	jmp nextpix


//-----------
//
// check intersections with horizontal walls
//
//-----------
	.balign	2				// EVEN
horizcheck:
	cmp	cx,bx
horizop:							// 0x7e = jle (xtilestep==-1)
	jle	vertentry					// 0x7d = jge (xtilestep==1)
horizentry:
	test	BYTE PTR [tilemap+di],0x0ff	// tilehit = *((byte *)tilemap+yspot);
	jnz	hithoriz
passhoriz:
	mov	BYTE PTR [spotvis+di],1		// *((byte *)spotvis+yspot) = true;
	add	bp,WORD PTR [ytilestep]		// ytile+=ytilestep
	mov	ax,WORD PTR [xstep]
	add	WORD PTR [xintercept],ax	// xintercept += xstep
	adc	cx,WORD PTR [xstep+2]
	mov	di,cx
	shl	di,6
	add	di,bp						// yspot = (xinttile<<6)+ytile
	jmp	horizcheck

	.balign	2				// EVEN
hithoriz:
	mov	al,BYTE PTR [tilemap+di]	// tilehit = *((byte *)tilemap+yspot);
	mov	BYTE PTR [tilehit],al
	or	al,al						// set flags
	js	horizdoor
	mov	WORD PTR [xintercept+2],cx
	mov	WORD PTR [xtile],cx
	mov	WORD PTR [yintercept],0
	mov	WORD PTR [yintercept+2],bp
	mov	WORD PTR [ytile],bp
	.att_syntax prefix
	lcall	$HitHorizWall@OZSEG16, $HitHorizWall	// call FAR HitHorizWall
	.intel_syntax noprefix
	jmp nextpix

//---------------------------------------------------------------------------
//
// next pixel over
//
//---------------------------------------------------------------------------

nextpix:
	mov	ax,WORD PTR [pixx]
	inc	ax
	mov	WORD PTR [pixx],ax
	cmp	ax,WORD PTR [viewwidth]
	jge	done
	jmp	pixxloop
done:
	pop	es
	pop	bp
	pop	di
	pop	si
	retf

//===========================================================================

//=============
//
// hit a special horizontal wall, so find which coordinate a door would be
// intersected at, and check to see if the door is open past that point
//
//=============
horizdoor:
	mov	WORD PTR [xtile],bx			// save off live register variables
	mov	WORD PTR [yintercept+2],dx

	test	al,0x040      				// both high bits set == pushable wall
	jnz	horizpushwall

	mov	bx,ax
	and	bx,0x7f						// strip high bit
	shl	bx,1                        // index into word width door table

	mov	ax,WORD PTR [xstep]
	mov	dx,WORD PTR [xstep+2]
	sar	dx,1
	rcr	ax,1						// half a step gets to door position

	add	ax,WORD PTR [xintercept]	// add half step to current intercept pos
	adc	dx,cx						// CX hold high word of xintercept

	cmp	cx,dx						// is it still in the same tile?
	je	hithmid
//
// midpoint is outside tile, so it hit the side of the wall before a door
//
continuehoriz:
	mov	bx,WORD PTR [xtile]			// reload register variables
	mov	dx,WORD PTR [yintercept+2]
	jmp	passhoriz					// continue tracing
//
// the trace hit the door plane at pixel position AX, see if the door is
// closed that much
//
hithmid:
	cmp	ax,WORD PTR [doorposition+bx]	// position of leading edge of door
	jb	continuehoriz
//
// draw the door
//
	mov	WORD PTR [xintercept],ax	// save pixel intercept position
	mov	WORD PTR [xintercept+2],cx

	mov	WORD PTR [yintercept],0x8000	// intercept in middle of tile
	mov	WORD PTR [yintercept+2],bp

	.att_syntax prefix
	lcall	$HitHorizDoor@OZSEG16, $HitHorizDoor	// call FAR HitHorizDoor
	.intel_syntax noprefix
	jmp	nextpix

//============
//
// hit a sliding horizontal wall
//
//============

horizpushwall:
	mov	ax,WORD PTR [xstep+2]		// multiply xstep by pwallmove (0-63)
	mul	WORD PTR [pwallpos]
	mov	bx,ax
	mov	ax,WORD PTR [xstep]
	mul	WORD PTR [pwallpos]
	add	dx,bx

	sar	dx,1						// then divide by 64 to accomplish a
	rcr	ax,1						// fixed point multiplication
	sar	dx,1
	rcr	ax,1
	sar	dx,1
	rcr	ax,1
	sar	dx,1
	rcr	ax,1
	sar	dx,1
	rcr	ax,1
	sar	dx,1
	rcr	ax,1

	add	ax,WORD PTR [xintercept]	// add partial step to current intercept
	adc	dx,cx						// CX hold high word of xintercept

	cmp	cx,dx						// is it still in the same tile?
	jne	continuehoriz				// no, it hit the side

//
// draw the pushable wall at the new height
//
	mov	WORD PTR [xintercept],ax	// save pixel intercept position
	mov	WORD PTR [xintercept+2],dx

	mov	WORD PTR [yintercept+2],bp
	mov	WORD PTR [yintercept],0

	.att_syntax prefix
	lcall	$HitHorizPWall@OZSEG16, $HitHorizPWall	// call FAR HitHorizPWall
	.intel_syntax noprefix
	jmp	nextpix



//===========================================================================

//=============
//
// hit a special vertical wall, so find which coordinate a door would be
// intersected at, and check to see if the door is open past that point
//
//=============
vertdoor:
	mov	WORD PTR [xtile],bx			// save off live register variables
	mov	WORD PTR [yintercept+2],dx

	test	al,0x040      				// both high bits set == pushable wall
	jnz	vertpushwall

	mov	bx,ax
	and	bx,0x7f						// strip high bit
	shl	bx,1                        // index into word width doorposition

	mov	ax,WORD PTR [ystep]
	mov	dx,WORD PTR [ystep+2]
	sar	dx,1
	rcr	ax,1						// half a step gets to door position

	add	ax,WORD PTR [yintercept]	// add half step to current intercept pos
	adc	dx,WORD PTR [yintercept+2]

	cmp	WORD PTR [yintercept+2],dx	// is it still in the same tile?
	je	hitvmid
//
// midpoint is outside tile, so it hit the side of the wall before a door
//
continuevert:
	mov	bx,WORD PTR [xtile]			// reload register variables
	mov	dx,WORD PTR [yintercept+2]
	jmp	passvert					// continue tracing
//
// the trace hit the door plane at pixel position AX, see if the door is
// closed that much
//
hitvmid:
	cmp	ax,WORD PTR [doorposition+bx]	// position of leading edge of door
	jb	continuevert
//
// draw the door
//
	mov	WORD PTR [yintercept],ax	// save pixel intercept position
	mov	WORD PTR [xintercept],0x8000	// intercept in middle of tile
	mov	ax,WORD PTR [xtile]
	mov	WORD PTR [xintercept+2],ax

	.att_syntax prefix
	lcall	$HitVertDoor@OZSEG16, $HitVertDoor	// call FAR HitVertDoor
	.intel_syntax noprefix
	jmp	nextpix

//============
//
// hit a sliding vertical wall
//
//============

vertpushwall:
	mov	ax,WORD PTR [ystep+2]		// multiply ystep by pwallmove (0-63)
	mul	WORD PTR [pwallpos]
	mov	bx,ax
	mov	ax,WORD PTR [ystep]
	mul	WORD PTR [pwallpos]
	add	dx,bx

	sar	dx,1						// then divide by 64 to accomplish a
	rcr	ax,1						// fixed point multiplication
	sar	dx,1
	rcr	ax,1
	sar	dx,1
	rcr	ax,1
	sar	dx,1
	rcr	ax,1
	sar	dx,1
	rcr	ax,1
	sar	dx,1
	rcr	ax,1

	add	ax,WORD PTR [yintercept]	// add partial step to current intercept
	adc	dx,WORD PTR [yintercept+2]

	cmp	WORD PTR [yintercept+2],dx	// is it still in the same tile?
	jne	continuevert				// no, it hit the side

//
// draw the pushable wall at the new height
//
	mov	WORD PTR [yintercept],ax	// save pixel intercept position
	mov	WORD PTR [yintercept+2],dx

	mov	bx,WORD PTR [xtile]
	mov	WORD PTR [xintercept+2],bx
	mov	WORD PTR [xintercept],0

	.att_syntax prefix
	lcall	$HitVertPWall@OZSEG16, $HitVertPWall	// call FAR HitVertPWall
	.intel_syntax noprefix
	jmp	nextpix

	.size	AsmRefresh, .-AsmRefresh
