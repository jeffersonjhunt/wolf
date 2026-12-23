/*
 * id_vl_a.S: id's ID_VL_A.ASM (VL_WaitVBL, VL_SetCRTC, VL_SetScreen, VL_ScreenToScreen and VL_VideoID), translated
 * instruction for instruction from TASM (IDEAL mode, and MASM mode for VL_VideoID) into gcc-ia16's assembler for
 * the golden reference build (spikes/golden/README.md). id's comments are kept; anything that had to differ is
 * marked "OO-2 reference:".
 *
 * OO-2 reference: TASM's MODEL MEDIUM,C made these far procedures with C names (_VL_WaitVBL ...); gcc-ia16's ELF
 * names have no leading underscore. Each procedure with arguments gets the frame TASM generates (push bp; mov
 * bp,sp; arguments from [bp+6]); USES registers are pushed after it and popped before "pop bp; retf". TASM's
 * local @@labels become .L labels, named for their procedure where two procedures share a name.
 */
	.arch i286
	.code16
	.intel_syntax noprefix

// INCLUDE 'ID_VL.EQU' (the values this file uses)
	SC_INDEX	=	0x03C4
	SC_MAPMASK	=	2
	CRTC_INDEX	=	0x03D4
	GC_INDEX	=	0x03CE
	GC_MODE		=	5
	ATR_INDEX	=	0x03c0
	ATR_PELPAN	=	19
	STATUS_REGISTER_1 =	0x03da

	SCREENSEG	=	0x0a000

/* DATASEG, from C (near, in DGROUP):
 *	EXTRN TimeCount:WORD	; incremented every 70th of a second (C: longword TimeCount; the low word is read)
 *	EXTRN linewidth:WORD	(C: unsigned linewidth)
 */
	.section .bss
	.balign	2
starttime:	.skip	2			// starttime dw ? (unused, as in id's)

	.section .fartext.id_vl_a,"ax",@progbits	// CODESEG

//;===========================================================================


//;==============
//;
//; VL_WaitVBL			******** NEW *********
//;
//; Wait for the vertical retrace (returns before the actual vertical sync)
//;
//;==============

	.global	VL_WaitVBL			// PROC VL_WaitVBL num:WORD
	.type	VL_WaitVBL, @function
VL_WaitVBL:
	push	bp
	mov	bp,sp
.Lwait_wait:

	mov	dx,STATUS_REGISTER_1

	mov	cx,WORD PTR [bp+6]		// mov cx,[num]
//;
//; wait for a display signal to make sure the raster isn't in the middle
//; of a sync
//;
.Lwait_waitnosync:
	in	al,dx
	test	al,8
	jnz	.Lwait_waitnosync


.Lwait_waitsync:
	in	al,dx
	test	al,8
	jz	.Lwait_waitsync

	loop	.Lwait_waitnosync

	pop	bp				// ret
	retf
	.size	VL_WaitVBL, .-VL_WaitVBL


//;===========================================================================

//;==============
//;
//; VL_SetCRTC
//;
//;==============

	.global	VL_SetCRTC			// PROC VL_SetCRTC crtc:WORD
	.type	VL_SetCRTC, @function
VL_SetCRTC:
	push	bp
	mov	bp,sp

//;
//; wait for a display signal to make sure the raster isn't in the middle
//; of a sync
//;
	cli

	mov	dx,STATUS_REGISTER_1

.Lcrtc_waitdisplay:
	in	al,dx
	test	al,1	// ;1 = display is disabled (HBL / VBL)
	jnz	.Lcrtc_waitdisplay


//;
//; set CRTC start
//;
//; for some reason, my XT's EGA card doesn't like word outs to the CRTC
//; index...
//;
	mov	cx,WORD PTR [bp+6]		// mov cx,[crtc]
	mov	dx,CRTC_INDEX
	mov	al,0x0c		// ;start address high register
	out	dx,al
	inc	dx
	mov	al,ch
	out	dx,al
	dec	dx
	mov	al,0x0d		// ;start address low register
	out	dx,al
	mov	al,cl
	inc	dx
	out	dx,al


	sti

	pop	bp				// ret
	retf
	.size	VL_SetCRTC, .-VL_SetCRTC



//;===========================================================================

//;==============
//;
//; VL_SetScreen
//;
//;==============

	.global	VL_SetScreen			// PROC VL_SetScreen crtc:WORD, pel:WORD
	.type	VL_SetScreen, @function
VL_SetScreen:
	push	bp
	mov	bp,sp


	mov	cx,WORD PTR [TimeCount]		// mov cx,[timecount]: if timecount goes up by two, the retrace
	add	cx,2				// ; period was missed (an interrupt covered it)

	mov	dx,STATUS_REGISTER_1

//;
//; wait for a display signal to make sure the raster isn't in the middle
//; of a sync
//;
.Lscreen_waitdisplay:
	in	al,dx
	test	al,1	// ;1 = display is disabled (HBL / VBL)
	jnz	.Lscreen_waitdisplay


.Lscreen_loop:
	sti
	jmp	.+2				// jmp $+2
	cli

	cmp	WORD PTR [TimeCount],cx		// ; will only happen if an interrupt is
	jae	.Lscreen_setcrtc		// ; straddling the entire retrace period

//;
//; when several succesive display not enableds occur,
//; the bottom of the screen has been hit
//;

	in	al,dx
	test	al,8
	jnz	.Lscreen_waitdisplay
	test	al,1
	jz	.Lscreen_loop

	in	al,dx
	test	al,8
	jnz	.Lscreen_waitdisplay
	test	al,1
	jz	.Lscreen_loop

	in	al,dx
	test	al,8
	jnz	.Lscreen_waitdisplay
	test	al,1
	jz	.Lscreen_loop

	in	al,dx
	test	al,8
	jnz	.Lscreen_waitdisplay
	test	al,1
	jz	.Lscreen_loop

	in	al,dx
	test	al,8
	jnz	.Lscreen_waitdisplay
	test	al,1
	jz	.Lscreen_loop


.Lscreen_setcrtc:


//;
//; set CRTC start
//;
//; for some reason, my XT's EGA card doesn't like word outs to the CRTC
//; index...
//;
	mov	cx,WORD PTR [bp+6]		// mov cx,[crtc]
	mov	dx,CRTC_INDEX
	mov	al,0x0c		// ;start address high register
	out	dx,al
	inc	dx
	mov	al,ch
	out	dx,al
	dec	dx
	mov	al,0x0d		// ;start address low register
	out	dx,al
	mov	al,cl
	inc	dx
	out	dx,al

//;
//; set horizontal panning
//;
	mov	dx,ATR_INDEX
	mov	al,ATR_PELPAN | 0x20		// ATR_PELPAN or 20h
	out	dx,al
	jmp	.+2				// jmp $+2
	mov	al,BYTE PTR [bp+8]		// mov al,[BYTE pel]: pel pan value
	out	dx,al

	sti

	pop	bp				// ret
	retf
	.size	VL_SetScreen, .-VL_SetScreen


//;===========================================================================


//;============================================================================
//;
//; VL_ScreenToScreen
//;
//; Basic block copy routine.  Copies one block of screen memory to another,
//; using write mode 1 (sets it and returns with write mode 0).  bufferofs is
//; NOT accounted for.
//;
//;============================================================================

	.global	VL_ScreenToScreen		// PROC VL_ScreenToScreen source:WORD, dest:WORD, wide:WORD, height:WORD
	.type	VL_ScreenToScreen, @function	// USES SI,DI
VL_ScreenToScreen:
	push	bp
	mov	bp,sp
	push	si
	push	di
	push	es				// OO-2 reference: ES is callee-saved in gcc-ia16's convention (Borland's let a routine change it)

	pushf
	cli

	mov	dx,SC_INDEX
	mov	ax,SC_MAPMASK+15*256
	out	dx,ax
	mov	dx,GC_INDEX
	mov	al,GC_MODE
	out	dx,al
	inc	dx
	in	al,dx
	and	al,~3				// NOT 3
	or	al,1
	out	dx,al

	popf

	mov	bx,WORD PTR [linewidth]
	sub	bx,WORD PTR [bp+10]		// sub bx,[wide]

	mov	ax,SCREENSEG
	mov	es,ax
	mov	ds,ax

	mov	si,WORD PTR [bp+6]		// mov si,[source]
	mov	di,WORD PTR [bp+8]		// mov di,[dest]: start at same place in all planes
	mov	dx,WORD PTR [bp+12]		// mov dx,[height]: scan lines to draw
	mov	ax,WORD PTR [bp+10]		// mov ax,[wide]

.Lsts_lineloop:
	mov	cx,ax
	rep	movsb
	add	si,bx
	add	di,bx

	dec	dx
	jnz	.Lsts_lineloop

	mov	dx,GC_INDEX+1
	in	al,dx
	and	al,~3				// NOT 3
	out	dx,al

	mov	ax,ss
	mov	ds,ax				// ;restore turbo's data segment

	pop	es
	pop	di				// ret
	pop	si
	pop	bp
	retf
	.size	VL_ScreenToScreen, .-VL_ScreenToScreen


//;===========================================================================


//	MASM
//;---------------------------------------------------------
//;
//; Name:	VL_VideoID
//;
//; Function:	Detects the presence of various video subsystems
//;
//; int VideoID;
//;
//; Subsystem ID values:
//; 	 0  = (none)
//; 	 1  = MDA
//; 	 2  = CGA
//; 	 3  = EGA
//; 	 4  = MCGA
//; 	 5  = VGA
//; 	80h = HGC
//; 	81h = HGC+
//; 	82h = Hercules InColor
//;
//;---------------------------------------------------------

//;---------------------------------------------------------
//;
//; Equates
//;
//;---------------------------------------------------------
// VIDstruct STRUC: corresponds to C data structure
	Video0Type	=	0	// DB ? ; first subsystem type
	Display0Type	=	1	// DB ? ; display attached to first subsystem
	Video1Type	=	2	// DB ? ; second subsystem type
	Display1Type	=	3	// DB ? ; display attached to second subsystem

// Device0 EQU word ptr Video0Type[di];  Device1 EQU word ptr Video1Type[di]

	MDA	=	1	// ; subsystem types
	CGA	=	2
	EGA	=	3
	MCGA	=	4
	VGA	=	5
	HGC	=	0x80
	HGCPlus	=	0x81
	InColor	=	0x82

	MDADisplay	=	1	// ; display types
	CGADisplay	=	2
	EGAColorDisplay	=	3
	PS2MonoDisplay	=	4
	PS2ColorDisplay	=	5

	TRUE	=	1
	FALSE	=	0

//;---------------------------------------------------------
//;
//; Program
//;
//;---------------------------------------------------------

Results:	.byte	0,0,0,0		// Results VIDstruct <> ;results go here!

EGADisplays:	.byte	CGADisplay	// ; 0000b, 0001b	(EGA switch values)
	.byte	EGAColorDisplay	// ; 0010b, 0011b
	.byte	MDADisplay	// ; 0100b, 0101b
	.byte	CGADisplay	// ; 0110b, 0111b
	.byte	EGAColorDisplay	// ; 1000b, 1001b
	.byte	MDADisplay	// ; 1010b, 1011b

DCCtable:	.byte	0,0	// ; translate table for INT 10h func 1Ah
	.byte	MDA,MDADisplay
	.byte	CGA,CGADisplay
	.byte	0,0
	.byte	EGA,EGAColorDisplay
	.byte	EGA,MDADisplay
	.byte	0,0
	.byte	VGA,PS2MonoDisplay
	.byte	VGA,PS2ColorDisplay
	.byte	0,0
	.byte	MCGA,EGAColorDisplay
	.byte	MCGA,PS2MonoDisplay
	.byte	MCGA,PS2ColorDisplay

TestSequence:	.byte	TRUE	// ; this list of flags and addresses
	.word	FindPS2		// ;  determines the order in which this
				// ;  program looks for the various
EGAflag:	.byte	0	// ;  subsystems
	.word	FindEGA

CGAflag:	.byte	0
	.word	FindCGA

Monoflag:	.byte	0
	.word	FindMono
TestSequenceEnd:

/* OO-2 reference: TASM's ($-TestSequence)/3, with the end marked by a label and GAS's x86 divide written \/ */
	NumberOfTests	=	(TestSequenceEnd-TestSequence)\/3


	.global	VL_VideoID			// VL_VideoID PROC (far: medium model)
	.type	VL_VideoID, @function
VL_VideoID:

	push	bp	// ; preserve caller registers
	mov	bp,sp
	push	ds
	push	si
	push	di

	push	cs
	pop	ds
//	ASSUME	DS:@Code

//; initialize the data structure that will contain the results

	lea	di,Results	// ; DS:DI -> start of data structure

	mov	WORD PTR [di+Video0Type],0	// mov Device0,0 ; zero these variables
	mov	WORD PTR [di+Video1Type],0	// mov Device1,0

//; look for the various subsystems using the subroutines whose addresses are
//; tabulated in TestSequence; each subroutine sets flags in TestSequence
//; to indicate whether subsequent subroutines need to be called

	mov	BYTE PTR [CGAflag],TRUE
	mov	BYTE PTR [EGAflag],TRUE
	mov	BYTE PTR [Monoflag],TRUE

	mov	cx,NumberOfTests
	mov	si,OFFSET TestSequence

.LL01:	lodsb		// ; AL := flag
	test	al,al
	lodsw		// ; AX := subroutine address
	jz	.LL02	// ; skip subroutine if flag is false

	push	si
	push	cx
	call	ax	// ; call subroutine to detect subsystem
	pop	cx
	pop	si

.LL02:	loop	.LL01

//; determine which subsystem is active

	call	FindActive

	mov	al,BYTE PTR [Results+Video0Type]	// mov al,Results.Video0Type
	mov	ah,0	// ; was:  Results.Display0Type

	pop	di	// ; restore caller registers and return
	pop	si
	pop	ds
	mov	sp,bp
	pop	bp
	retf
	.size	VL_VideoID, .-VL_VideoID


//;
//; FindPS2
//;
//; This subroutine uses INT 10H function 1Ah to determine the video BIOS
//; Display Combination Code (DCC) for each video subsystem present.
//;

FindPS2:			// FindPS2 PROC near

	mov	ax,0x1A00
	int	0x10	// ; call video BIOS for info

	cmp	al,0x1A
	jne	.LL13	// ; exit if function not supported (i.e.,
			// ;  no MCGA or VGA in system)

//; convert BIOS DCCs into specific subsystems & displays

	mov	cx,bx
	xor	bh,bh	// ; BX := DCC for active subsystem

	or	ch,ch
	jz	.LL11	// ; jump if only one subsystem present

	mov	bl,ch	// ; BX := inactive DCC
	add	bx,bx
	mov	ax,WORD PTR [bx+DCCtable]	// mov ax,[bx+offset DCCtable]

	mov	WORD PTR [di+Video1Type],ax	// mov Device1,ax

	mov	bl,cl
	xor	bh,bh	// ; BX := active DCC

.LL11:	add	bx,bx
	mov	ax,WORD PTR [bx+DCCtable]	// mov ax,[bx+offset DCCtable]

	mov	WORD PTR [di+Video0Type],ax	// mov Device0,ax

//; reset flags for subsystems that have been ruled out

	mov	BYTE PTR [CGAflag],FALSE
	mov	BYTE PTR [EGAflag],FALSE
	mov	BYTE PTR [Monoflag],FALSE

	lea	bx,[di+Video0Type]	// ; if the BIOS reported an MDA ...
	cmp	BYTE PTR [bx],MDA
	je	.LL12

	lea	bx,[di+Video1Type]
	cmp	BYTE PTR [bx],MDA
	jne	.LL13

.LL12:	mov	WORD PTR [bx],0    // ; ... Hercules can't be ruled out
	mov	BYTE PTR [Monoflag],TRUE

.LL13:	ret

//; FindPS2 ENDP


//;
//; FindEGA
//;
//; Look for an EGA.  This is done by making a call to an EGA BIOS function
//;  which doesn't exist in the default (MDA, CGA) BIOS.

FindEGA:		// FindEGA PROC near ; Caller: AH = flags ; Returns: AH = flags ; Video0Type and Display0Type updated

	mov	bl,0x10	// ; BL := 10h (return EGA info)
	mov	ah,0x12	// ; AH := INT 10H function number
	int	0x10	// ; call EGA BIOS for info
			// ; if EGA BIOS is present,
			// ;  BL <> 10H
			// ;  CL = switch setting
	cmp	bl,0x10
	je	.LL22	// ; jump if EGA BIOS not present

	mov	al,cl
	shr	al,1	// ; AL := switches/2
	mov	bx,OFFSET EGADisplays
	xlat		// ; determine display type from switches
	mov	ah,al	// ; AH := display type
	mov	al,EGA	// ; AL := subystem type
	call	FoundDevice

	cmp	ah,MDADisplay
	je	.LL21	// ; jump if EGA has a monochrome display

	mov	BYTE PTR [CGAflag],FALSE	// ; no CGA if EGA has color display
	jmp	short .LL22

.LL21:	mov	BYTE PTR [Monoflag],FALSE	// ; EGA has a mono display, so MDA and
			// ;  Hercules are ruled out
.LL22:	ret

//; FindEGA ENDP

//;
//; FindCGA
//;
//; This is done by looking for the CGA's 6845 CRTC at I/O port 3D4H.
//;
FindCGA:		// FindCGA PROC near ; Returns: VIDstruct updated

	mov	dx,0x3D4	// ; DX := CRTC address port
	call	Find6845
	jc	.LL31	// ; jump if not present

	mov	al,CGA
	mov	ah,CGADisplay
	call	FoundDevice

.LL31:	ret

//; FindCGA ENDP

//;
//; FindMono
//;
//; This is done by looking for the MDA's 6845 CRTC at I/O port 3B4H.  If
//; a 6845 is found, the subroutine distinguishes between an MDA
//; and a Hercules adapter by monitoring bit 7 of the CRT Status byte.
//; This bit changes on Hercules adapters but does not change on an MDA.
//;
//; The various Hercules adapters are identified by bits 4 through 6 of
//; the CRT Status value:
//;
//; 000b = HGC
//; 001b = HGC+
//; 101b = InColor card
//;

FindMono:		// FindMono PROC near ; Returns: VIDstruct updated

	mov	dx,0x3B4	// ; DX := CRTC address port
	call	Find6845
	jc	.LL44	// ; jump if not present

	mov	dl,0x0BA	// ; DX := 3BAh (status port)
	in	al,dx
	and	al,0x80
	mov	ah,al	// ; AH := bit 7 (vertical sync on HGC)

	mov	cx,0x8000	// ; do this 32768 times
.LL41:	in	al,dx
	and	al,0x80	// ; isolate bit 7
	cmp	ah,al
	loope	.LL41	// ; wait for bit 7 to change
	jne	.LL42	// ; if bit 7 changed, it's a Hercules

	mov	al,MDA	// ; if bit 7 didn't change, it's an MDA
	mov	ah,MDADisplay
	call	FoundDevice
	jmp	short .LL44

.LL42:	in	al,dx
	mov	dl,al	// ; DL := value from status port
	and	dl,0b01110000	// ; mask bits 4 thru 6

	mov	ah,MDADisplay	// ; assume it's a monochrome display

	mov	al,HGCPlus	// ; look for an HGC+
	cmp	dl,0b00010000
	je	.LL43	// ; jump if it's an HGC+

	mov	al,HGC	// ; look for an InColor card or HGC
	cmp	dl,0b01010000
	jne	.LL43	// ; jump if it's not an InColor card

	mov	al,InColor	// ; it's an InColor card
	mov	ah,EGAColorDisplay

.LL43:	call	FoundDevice

.LL44:	ret

//; FindMono ENDP

//;
//; Find6845
//;
//; This routine detects the presence of the CRTC on a MDA, CGA or HGC.
//; The technique is to write and read register 0Fh of the chip (cursor
//; low).  If the same value is read as written, assume the chip is
//; present at the specified port addr.
//;

Find6845:		// Find6845 PROC near ; Caller: DX = port addr ; Returns: cf set if not present
	mov	al,0x0F
	out	dx,al	// ; select 6845 reg 0Fh (Cursor Low)
	inc	dx
	in	al,dx	// ; AL := current Cursor Low value
	mov	ah,al	// ; preserve in AH
	mov	al,0x66	// ; AL := arbitrary value
	out	dx,al	// ; try to write to 6845

	mov	cx,0x100
.LL51:	loop	.LL51	// ; wait for 6845 to respond

	in	al,dx
	xchg	ah,al	// ; AH := returned value
			// ; AL := original value
	out	dx,al	// ; restore original value

	cmp	ah,0x66	// ; test whether 6845 responded
	je	.LL52	// ; jump if it did (cf is reset)

	stc		// ; set carry flag if no 6845 present

.LL52:	ret

//; Find6845 ENDP


//;
//; FindActive
//;
//; This subroutine stores the currently active device as Device0.  The
//; current video mode determines which subsystem is active.
//;

FindActive:		// FindActive PROC near

	cmp	WORD PTR [di+Video1Type],0	// cmp word ptr Device1,0
	je	.LL63	// ; exit if only one subsystem

	cmp	BYTE PTR [di+Video0Type],4	// ; exit if MCGA or VGA present
	jge	.LL63	// ;  (INT 10H function 1AH
	cmp	BYTE PTR [di+Video1Type],4	// ;  already did the work)
	jge	.LL63

	mov	ah,0x0F
	int	0x10	// ; AL := current BIOS video mode

	and	al,7
	cmp	al,7	// ; jump if monochrome
	je	.LL61	// ;  (mode 7 or 0Fh)

	cmp	BYTE PTR [di+Display0Type],MDADisplay
	jne	.LL63	// ; exit if Display0 is color
	jmp	short .LL62

.LL61:	cmp	BYTE PTR [di+Display0Type],MDADisplay
	je	.LL63	// ; exit if Display0 is monochrome

.LL62:	mov	ax,WORD PTR [di+Video0Type]	// mov ax,Device0 ; make Device0 currently active
	xchg	ax,WORD PTR [di+Video1Type]	// xchg ax,Device1
	mov	WORD PTR [di+Video0Type],ax	// mov Device0,ax

.LL63:	ret

//; FindActive ENDP


//;
//; FoundDevice
//;
//; This routine updates the list of subsystems.
//;

FoundDevice:		// FoundDevice PROC near ; Caller: AH = display # ; AL = subsystem # ; Destroys: BX
	lea	bx,[di+Video0Type]
	cmp	BYTE PTR [bx],0
	je	.LL71	// ; jump if 1st subsystem

	lea	bx,[di+Video1Type]	// ; must be 2nd subsystem

.LL71:	mov	WORD PTR [bx],ax	// ; update list entry
	ret

//; FoundDevice ENDP
