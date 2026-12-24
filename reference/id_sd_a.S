/*
 * id_sd_a.S: id's ID_SD_A.ASM (the Sound Manager's timer 0 services), translated for the golden reference from
 * TASM's IDEAL mode to GNU as, instruction for instruction (spikes/golden/README.md). Only the syntax changes:
 * - TASM's MODEL MEDIUM,C procs are far procs here too, in one far code segment (so the cs: variables are
 *   shared), and C's names have no leading underscore.
 * - "CALL alOut C,a,b" is written out as Borland's C call: push b, push a, far call, add sp,4.
 * - id's alOut was Borland inline asm that left ES alone; gcc-ia16 may change ES in a call, so the sequencer
 *   loop, which keeps its pointer in ES:DI across the call, saves ES around it.
 * - DEBUG was 0 in id's file, so its border-colour code is left out.
 */
	.arch	i286,jumps
	.code16
	.intel_syntax noprefix

	/* ID_SD.EQU */
	.set	pcTimer,	0x42
	.set	pcTAccess,	0x43
	.set	pcSpeaker,	0x61
	.set	alFreqL,	0xa0
	.set	alFreqH,	0xb0

/*============================================================================ DATASEG */

	.data
count_time:	.word	0		/* TASM: dw ? */
count_fx:	.word	0		/* TASM: dw ? */

pcdtab:		.fill	128, 1, 0	/* 00b */
		.fill	128, 1, 2	/* 10b */

/*============================================================================ CODESEG */

	.section .fartext.id_sd_a.53$,"ax",@progbits

MyDS:		.word	0
pcindicate:	.word	0
extreme:	.word	0

/* far call to a C function f (an EXTRN FAR in id's file) */
	.macro	FARCALL f
	.att_syntax prefix
	lcall	$\f@OZSEG16, $\f
	.intel_syntax noprefix
	.endm

/* CALL alOut C,a,b */
	.macro	CALLALOUT a, b
	push	\b
	push	\a
	FARCALL	alOut
	add	sp, 4
	.endm

/*
 * PROC SDL_SetDS
 */
	.global	SDL_SetDS
	.type	SDL_SetDS, @function
SDL_SetDS:
	mov	ax, ds
	mov	WORD PTR cs:[MyDS], ds
	retf
	.size	SDL_SetDS, .-SDL_SetDS

/*
 *	COMMONSTART
 *	Macro used for common prefix code
 */
	.macro	COMMONSTART
	push	ds
	push	ax

	mov	ds, WORD PTR cs:[MyDS]
	inc	WORD PTR [HackCount]
	.endm

/*
 *	DOFX
 *	Macro used to do the sound effects code
 *	(p is the label prefix: TASM's @@ labels are local to each PROC)
 */
	.macro	DOFX p
	les	di, DWORD PTR [pcSound]		/* PC sound effects */
	mov	ax, es
	or	ax, di
	jz	\p\()_nopc			/* nil pointer - no PC sound effect going */

	mov	bl, BYTE PTR es:[di]		/* Get the byte */
	inc	WORD PTR [pcSound]		/* Increment pointer */
	cmp	BYTE PTR [pcLastSample], bl	/* Is this sample the same as last? */
	jz	\p\()_pcsame			/* Yep - don't do anything */
	mov	BYTE PTR [pcLastSample], bl	/* No, save it for next time */

	or	bl, bl
	jz	\p\()_pcoff			/* If 0, turn sounds off */
	xor	bh, bh
	shl	bx, 1
	mov	bx, WORD PTR [pcSoundLookup+bx]	/* Use byte as index into frequency table */

	mov	al, 0xb6			/* Write to channel 2 (speaker) timer */
	out	pcTAccess, al
	mov	al, bl
	out	pcTimer, al			/* Low byte */
	mov	al, bh
	out	pcTimer, al			/* High byte */

	in	al, pcSpeaker			/* Turn the speaker & gate on */
	or	al, 3
	out	pcSpeaker, al

	jmp	\p\()_pcsame

\p\()_pcoff:
	in	al, pcSpeaker			/* Turn the speaker & gate off */
	and	al, 0xfc			/* ~3 */
	out	pcSpeaker, al

\p\()_pcsame:
	dec	WORD PTR [pcLengthLeft]		/* Decrement length */
	jnz	\p\()_nopc			/* If not 0, we're not done with the sound */

	mov	ax, 0
	mov	WORD PTR [pcSound], ax		/* Zero the pointer */
	mov	WORD PTR [pcSound+2], ax
	mov	WORD PTR [SoundNumber], ax	/* Indicate no sound */
	mov	WORD PTR [SoundPriority], ax	/*  with no priority */

	in	al, pcSpeaker			/* Turn the speaker off */
	and	al, 0xfd			/* ~2 */
	out	pcSpeaker, al
\p\()_nopc:

	les	di, DWORD PTR [alSound]		/* AdLib sound effects */
	mov	ax, es
	or	ax, di
	jz	\p\()_noal			/* nil pointer - no AdLib effect going */

	xor	ah, ah
	mov	al, BYTE PTR es:[di]
	or	al, al
	jz	\p\()_aldone

	CALLALOUT alFreqL, ax
	mov	ax, WORD PTR [alBlock]

\p\()_aldone:
	CALLALOUT alFreqH, ax
	inc	WORD PTR [alSound]
	dec	WORD PTR [alLengthLeft]
	jnz	\p\()_noal

#ifdef OO2REF_TIMING	/* OO-2 reference: the timing log (oo2ref_timing.c): when an AdLib sound runs out, by interrupt count */
	mov	ax, WORD PTR [SoundNumber]
	mov	WORD PTR [oo2ref_alendsound], ax
	mov	ax, WORD PTR [HackCount]
	mov	WORD PTR [oo2ref_alendhack], ax
	inc	WORD PTR [oo2ref_alends]
#endif
	mov	ax, 0
	mov	WORD PTR [alSound], ax		/* Zero the pointer */
	mov	WORD PTR [alSound+2], ax
	mov	WORD PTR [SoundNumber], ax	/* Indicate no sound */
	mov	WORD PTR [SoundPriority], ax	/*  with no priority */
	CALLALOUT alFreqH, ax			/* Turn off the sound */
\p\()_noal:
	.endm

/*
 *	TIME
 */
	.macro	TIME p
	cmp	WORD PTR [count_time], 2
	jb	\p\()_notime
	add	WORD PTR [LocalTime], 1
	adc	WORD PTR [LocalTime+2], 0
	add	WORD PTR [TimeCount], 1
	adc	WORD PTR [TimeCount+2], 0
	mov	WORD PTR [count_time], 0
\p\()_notime:
	.endm

/*
 *	COMMONEND
 *	Macro used for common suffix code
 */
	.macro	COMMONEND p
\p\()_fullexit:
	pop	es
	popa

\p\()_nosave:
	mov	ax, WORD PTR [TimerDivisor]
	add	WORD PTR [TimerCount], ax
	jnc	\p\()_myack

	pushf
	call	DWORD PTR [t0OldService]
	jmp	\p\()_out

\p\()_myack:
	mov	al, 0x20
	out	0x20, al

\p\()_out:
	pop	ax
	pop	ds

	iret
	.endm

/*
 *	SDL_SBServiceEntry
 *	OO-2 reference: the SoundBlaster IRQ's entry. It does what a Borland interrupt function's prologue did (save the
 *	registers, load DS with DGROUP) before any memory access, then calls SDL_SBService as an ordinary far C function.
 *	gcc-ia16's own interrupt prologue spills to [bp] through the interrupted DS, which is not DGROUP inside ScaleLine.
 */
	.global	SDL_SBServiceEntry
	.type	SDL_SBServiceEntry, @function
SDL_SBServiceEntry:
	pusha
	push	ds
	push	es
	mov	ds, WORD PTR cs:[MyDS]
	cld
	FARCALL	SDL_SBService
	pop	es
	pop	ds
	popa
	iret
	.size	SDL_SBServiceEntry, .-SDL_SBServiceEntry

/*
 *	SDL_IndicatePC
 *	PROC SDL_IndicatePC on:WORD (TASM made the bp frame)
 */
	.global	SDL_IndicatePC
	.type	SDL_IndicatePC, @function
SDL_IndicatePC:
	push	bp
	mov	bp, sp
	mov	ax, WORD PTR [bp+6]		/* [on] */
	mov	WORD PTR cs:[pcindicate], ax
	pop	bp
	retf
	.size	SDL_IndicatePC, .-SDL_IndicatePC

/*
 *	SDL_t0ExtremeAsmService
 *	Timer 0 ISR 7000Hz interrupts
 */
	.global	SDL_t0ExtremeAsmService
	.type	SDL_t0ExtremeAsmService, @function
SDL_t0ExtremeAsmService:
	push	ax
	mov	al, BYTE PTR cs:[pcindicate]
	or	al, al
	jz	ex_done

	push	ds
	push	es
	pusha

	mov	ds, WORD PTR cs:[MyDS]

	les	di, DWORD PTR [pcSound]
	mov	ax, es
	or	ax, di
	jz	ex_donereg			/* nil pointer */

	mov	bl, BYTE PTR es:[di]		/* Get the byte */
	inc	WORD PTR [pcSound]		/* Increment pointer */

	and	bl, 0xe0			/* 11100000b: Nuke some of the precision */

	xor	bh, bh
	mov	ah, BYTE PTR [pcdtab+bx]	/* Translate the byte */

	in	al, pcSpeaker
	and	al, 0xfc			/* 11111100b */
	or	al, ah
	out	pcSpeaker, al

	dec	WORD PTR [pcLengthLeft]
	jnz	ex_donereg

	mov	WORD PTR [pcSound], 0		/* We're done with this sample */
	mov	WORD PTR [pcSound+2], 0

	in	al, pcSpeaker
	and	al, 0xfc			/* 11111100b */
	out	pcSpeaker, al

	FARCALL	SDL_DigitizedDone

ex_donereg:
	popa
	pop	es
	pop	ds

ex_done:
	inc	WORD PTR cs:[extreme]
	cmp	WORD PTR cs:[extreme], 10
	jae	ex_tofast

	mov	al, 0x20
	out	0x20, al
	pop	ax
	iret

ex_tofast:
	mov	WORD PTR cs:[extreme], 0
	pop	ax

/*	jmp	SDL_t0FastAsmService		; Drops through to SDL_t0FastAsmService */
	.size	SDL_t0ExtremeAsmService, .-SDL_t0ExtremeAsmService

/*
 *	SDL_t0FastAsmService
 *	Timer 0 ISR for 700Hz interrupts
 */
	.global	SDL_t0FastAsmService
	.type	SDL_t0FastAsmService, @function
SDL_t0FastAsmService:
	COMMONSTART

	inc	WORD PTR [count_fx]		/* Time to do PC/AdLib effects & time? */
	cmp	WORD PTR [count_fx], 5
	jae	fa_dofull

	mov	ax, WORD PTR [sqActive]		/* Is the sequencer active? */
	or	ax, ax
	jnz	fa_dofull

	mov	ax, WORD PTR [ssSample]		/* Is there a sample for the Sound Src? */
	or	ax, WORD PTR [ssSample+2]
	jz	fa_nosave

fa_dofull:
	pusha
	push	es

	cmp	WORD PTR [count_fx], 5
	jb	fa_nofx
	mov	WORD PTR [count_fx], 0
	DOFX	fa

	inc	WORD PTR [count_time]
	TIME	fa
fa_nofx:

	mov	ax, WORD PTR [sqActive]
	or	ax, ax
	jz	fa_nosq

	mov	ax, WORD PTR [sqHackLen]
	or	ax, ax
	jz	fa_sqdone

	les	di, DWORD PTR [sqHackPtr]
fa_sqloop:
	mov	ax, WORD PTR [sqHackTime+2]
	cmp	ax, WORD PTR [alTimeCount+2]
	ja	fa_sqdone
	mov	ax, WORD PTR [sqHackTime]
	cmp	ax, WORD PTR [alTimeCount]
	ja	fa_sqdone

	mov	ax, WORD PTR es:[di+2]		/* Get time to next event */
	add	ax, WORD PTR [alTimeCount]
	mov	WORD PTR [sqHackTime], ax
	mov	ax, WORD PTR [alTimeCount+2]
	adc	ax, 0
	mov	WORD PTR [sqHackTime+2], ax

	mov	ax, WORD PTR es:[di]		/* Get register/value pair */
	xor	bh, bh
	mov	bl, ah
	xor	ah, ah
	push	es				/* OO-2 reference: gcc's alOut may change ES */
	CALLALOUT ax, bx
	pop	es

	add	di, 4
	mov	WORD PTR [sqHackPtr], di

	sub	WORD PTR [sqHackLen], 4
	jnz	fa_sqloop

fa_sqdone:
	add	WORD PTR [alTimeCount], 1
	adc	WORD PTR [alTimeCount+2], 0
	mov	ax, WORD PTR [sqHackLen]
	or	ax, ax
	jnz	fa_nosq

	mov	ax, WORD PTR [sqHack]		/* Copy pointer */
	mov	WORD PTR [sqHackPtr], ax
	mov	ax, WORD PTR [sqHack+2]
	mov	WORD PTR [sqHackPtr+2], ax

	mov	ax, WORD PTR [sqHackSeqLen]	/* Copy length */
	mov	WORD PTR [sqHackLen], ax

	mov	ax, 0
	mov	WORD PTR [alTimeCount], ax	/* Reset time counts */
	mov	WORD PTR [alTimeCount+2], ax
	mov	WORD PTR [sqHackTime], ax
	mov	WORD PTR [sqHackTime+2], ax
fa_nosq:

	les	di, DWORD PTR [ssSample]	/* Get pointer to Sound Source sample */
	mov	ax, es
	or	ax, di
	jz	fa_ssdone			/* If nil, skip this */

fa_ssloop:
	mov	dx, WORD PTR [ssStatus]		/* Check to see if FIFO has any empty slots */
	in	al, dx
	test	al, 0x40
	jnz	fa_ssdone			/* Nope - don't push any more data out */

	mov	dx, WORD PTR [ssData]
	mov	al, BYTE PTR es:[di]		/* al = *ssSample */
	out	dx, al				/* Pump the value out */

	mov	dx, WORD PTR [ssControl]	/* Pulse printer select */
	mov	al, BYTE PTR [ssOff]
	out	dx, al
	push	ax
	pop	ax
	mov	al, BYTE PTR [ssOn]
	out	dx, al

	push	ax				/* Delay a short while */
	pop	ax

	inc	di
	mov	WORD PTR [ssSample], di		/* ssSample++ */

	dec	WORD PTR [ssLengthLeft]
	jnz	fa_ssloop

	mov	WORD PTR [ssSample], 0		/* We're done with this sample */
	mov	WORD PTR [ssSample+2], 0

	FARCALL	SDL_DigitizedDone
fa_ssdone:

	COMMONEND fa
	.size	SDL_t0FastAsmService, .-SDL_t0FastAsmService

/*
 *	SDL_t0SlowAsmService
 *	Timer 0 ISR for 140Hz interrupts
 */
	.global	SDL_t0SlowAsmService
	.type	SDL_t0SlowAsmService, @function
SDL_t0SlowAsmService:
	push	ds
	push	ax

	mov	ds, WORD PTR cs:[MyDS]

	inc	WORD PTR [count_time]
	TIME	sl

	mov	ax, WORD PTR [pcSound]		/* Is there a PC sound effect going? */
	or	ax, WORD PTR [pcSound+2]
	jnz	sl_dofull

	mov	ax, WORD PTR [alSound]		/* Is there an AdLib sound effect going? */
	or	ax, WORD PTR [alSound+2]
	jz	sl_nosave

sl_dofull:
	pusha
	push	es

	DOFX	sl

	COMMONEND sl
	.size	SDL_t0SlowAsmService, .-SDL_t0SlowAsmService
