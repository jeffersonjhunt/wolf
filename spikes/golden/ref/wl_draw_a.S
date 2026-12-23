/*
 * wl_draw_a.S: id's ScalePost (WL_DRAW.C) and ScaleLine (WL_SCALE.C), which Borland C compiled from inline asm,
 * moved whole into an assembly file for gcc-ia16's assembler. OO-2 reference: gcc's inline asm cannot take
 * routines that use bp as a pointer and call the compiled scalers with ds switched. Instruction for instruction
 * id's; only the frame is spelled out (Borland saved bp, si and di around them).
 */
	.arch i286
	.code16
	.intel_syntax noprefix

	.set	SCREENSEG, 0xa000
	.set	SC_INDEX, 0x3c4
	.set	OP_RETF, 0xcb

	.section .fartext.wl_draw_a,"ax",@progbits

/*
 * void ScalePost (void)		// VGA version
 */
	.global	ScalePost
ScalePost:
	push	bp
	push	si
	push	di
	push	es					// OO-2 reference: ES is callee-saved in gcc-ia16's convention (Borland's let a routine change it)

	mov	ax,SCREENSEG
	mov	es,ax

	mov	bx,WORD PTR [postx]
	shl	bx,1
	mov	bp,WORD PTR [wallheight+bx]		// fractional height (low 3 bits frac)
	and	bp,0xfff8				// bp = heightscaler*4
	shr	bp,1
	cmp	bp,WORD PTR [maxscaleshl2]
	jle	.Lheightok
	mov	bp,WORD PTR [maxscaleshl2]
.Lheightok:
	add	bp,OFFSET fullscalefarcall
	//
	// scale a byte wide strip of wall
	//
	mov	bx,WORD PTR [postx]
	mov	di,bx
	shr	di,2						// X in bytes
	add	di,WORD PTR [bufferofs]

	and	bx,3
	shl	bx,3						// bx = pixel*8+pixwidth
	add	bx,WORD PTR [postwidth]

	mov	al,BYTE PTR [mapmasks1-1+bx]	// -1 because no widths of 0
	mov	dx,SC_INDEX+1
	out	dx,al						// set bit mask register
	lds	si,DWORD PTR [postsource]
	call	DWORD PTR [bp]				// scale the line of pixels

	mov	al,BYTE PTR ss:[mapmasks2-1+bx]   // -1 because no widths of 0
	or	al,al
	jz	.Lnomore

	//
	// draw a second byte for vertical strips that cross two bytes
	//
	inc	di
	out	dx,al						// set bit mask register
	call	DWORD PTR [bp]				// scale the line of pixels

	mov	al,BYTE PTR ss:[mapmasks3-1+bx]	// -1 because no widths of 0
	or	al,al
	jz	.Lnomore
	//
	// draw a third byte for vertical strips that cross three bytes
	//
	inc	di
	out	dx,al						// set bit mask register
	call	DWORD PTR [bp]				// scale the line of pixels


.Lnomore:
	mov	ax,ss
	mov	ds,ax

	pop	es
	pop	di
	pop	si
	pop	bp
	retf

/*
 * void ScaleLine (void)
 *
 * linescale should have the high word set to the segment of the scaler
 */
	.global	ScaleLine
ScaleLine:
	push	bp
	push	si
	push	di
	push	es					// OO-2 reference: ES is callee-saved in gcc-ia16's convention (Borland's let a routine change it)

	mov	cx,WORD PTR [linescale+2]
	mov	es,cx						// segment of scaler

	mov	bp,WORD PTR [linecmds]
	mov	dx,SC_INDEX+1				// to set SC_MAPMASK

	mov	bx,WORD PTR [slinex]
	mov	di,bx
	shr	di,2						// X in bytes
	add	di,WORD PTR [bufferofs]
	and	bx,3
	shl	bx,3
	add	bx,WORD PTR [slinewidth]				// bx = (pixel*8+pixwidth)
	mov	al,BYTE PTR [mapmasks3-1+bx]	// -1 because pixwidth of 1 is first
	mov	ds,WORD PTR [linecmds+2]
	or	al,al
	jz	.Lnotthreebyte				// scale across three bytes
	jmp	.Lthreebyte
.Lnotthreebyte:
	mov	al,BYTE PTR ss:[mapmasks2-1+bx]	// -1 because pixwidth of 1 is first
	or	al,al
	jnz	.Ltwobyte						// scale across two bytes

//
// one byte scaling
//
	mov	al,BYTE PTR ss:[mapmasks1-1+bx]	// -1 because pixwidth of 1 is first
	out	dx,al						// set map mask register

.Lscalesingle:

	mov	bx,WORD PTR ds:[bp]					// table location of rtl to patch
	or	bx,bx
	jz	.Llinedone					// 0 signals end of segment list
	mov	bx,WORD PTR es:[bx]
	mov	dl,BYTE PTR es:[bx]					// save old value
	mov	BYTE PTR es:[bx],OP_RETF	// patch a RETF in
	mov	si,WORD PTR ds:[bp+4]				// table location of entry spot
	mov	ax,WORD PTR es:[si]
	mov	WORD PTR ss:[linescale],ax	// call here to start scaling
	mov	si,WORD PTR ds:[bp+2]				// corrected top of shape for this segment
	add	bp,6						// next segment list

	mov	ax,SCREENSEG
	mov	es,ax
	call	DWORD PTR ss:[linescale]				// scale the segment of pixels

	mov	es,cx						// segment of scaler
	mov	BYTE PTR es:[bx],dl			// unpatch the RETF
	jmp	.Lscalesingle					// do the next segment


//
// done
//
.Llinedone:
	mov	ax,ss
	mov	ds,ax
	pop	es
	pop	di
	pop	si
	pop	bp
	retf

//
// two byte scaling
//
.Ltwobyte:
	mov	BYTE PTR ss:[mask2],al
	mov	al,BYTE PTR ss:[mapmasks1-1+bx]	// -1 because pixwidth of 1 is first
	mov	BYTE PTR ss:[mask1],al

.Lscaledouble:

	mov	bx,WORD PTR ds:[bp]					// table location of rtl to patch
	or	bx,bx
	jz	.Llinedone					// 0 signals end of segment list
	mov	bx,WORD PTR es:[bx]
	mov	cl,BYTE PTR es:[bx]					// save old value
	mov	BYTE PTR es:[bx],OP_RETF	// patch a RETF in
	mov	si,WORD PTR ds:[bp+4]				// table location of entry spot
	mov	ax,WORD PTR es:[si]
	mov	WORD PTR ss:[linescale],ax	// call here to start scaling
	mov	si,WORD PTR ds:[bp+2]				// corrected top of shape for this segment
	add	bp,6						// next segment list

	mov	ax,SCREENSEG
	mov	es,ax
	mov	al,BYTE PTR ss:[mask1]
	out	dx,al						// set map mask register
	call	DWORD PTR ss:[linescale]				// scale the segment of pixels
	inc	di
	mov	al,BYTE PTR ss:[mask2]
	out	dx,al						// set map mask register
	call	DWORD PTR ss:[linescale]				// scale the segment of pixels
	dec	di

	mov	es,WORD PTR ss:[linescale+2] // segment of scaler
	mov	BYTE PTR es:[bx],cl			// unpatch the RETF
	jmp	.Lscaledouble					// do the next segment


//
// three byte scaling
//
.Lthreebyte:
	mov	BYTE PTR ss:[mask3],al
	mov	al,BYTE PTR ss:[mapmasks2-1+bx]	// -1 because pixwidth of 1 is first
	mov	BYTE PTR ss:[mask2],al
	mov	al,BYTE PTR ss:[mapmasks1-1+bx]	// -1 because pixwidth of 1 is first
	mov	BYTE PTR ss:[mask1],al

.Lscaletriple:

	mov	bx,WORD PTR ds:[bp]					// table location of rtl to patch
	or	bx,bx
	jz	.Llinedone					// 0 signals end of segment list
	mov	bx,WORD PTR es:[bx]
	mov	cl,BYTE PTR es:[bx]					// save old value
	mov	BYTE PTR es:[bx],OP_RETF	// patch a RETF in
	mov	si,WORD PTR ds:[bp+4]				// table location of entry spot
	mov	ax,WORD PTR es:[si]
	mov	WORD PTR ss:[linescale],ax	// call here to start scaling
	mov	si,WORD PTR ds:[bp+2]				// corrected top of shape for this segment
	add	bp,6						// next segment list

	mov	ax,SCREENSEG
	mov	es,ax
	mov	al,BYTE PTR ss:[mask1]
	out	dx,al						// set map mask register
	call	DWORD PTR ss:[linescale]				// scale the segment of pixels
	inc	di
	mov	al,BYTE PTR ss:[mask2]
	out	dx,al						// set map mask register
	call	DWORD PTR ss:[linescale]				// scale the segment of pixels
	inc	di
	mov	al,BYTE PTR ss:[mask3]
	out	dx,al						// set map mask register
	call	DWORD PTR ss:[linescale]				// scale the segment of pixels
	dec	di
	dec	di

	mov	es,WORD PTR ss:[linescale+2] // segment of scaler
	mov	BYTE PTR es:[bx],cl			// unpatch the RETF
	jmp	.Lscaletriple					// do the next segment
