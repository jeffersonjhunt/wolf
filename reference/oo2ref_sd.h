/*
 * oo2ref_sd.h: helpers for ID_SD.C's Borland inline asm, as gcc-ia16 C (spikes/golden/README.md).
 * Included only by ID_SD.C, only when OO2REF is defined.
 */
#ifndef OO2REF_SD_H
#define OO2REF_SD_H

/* "mov dx,port" then n times "in al,dx": a delay by reads of an I/O port, kept read for read. */
static inline void oo2ref_inloop (unsigned port, unsigned n)
{
	while (n--)
		(void)inportb (port);
}

/* n times "push ax; pop ax": id's short delay between Sound Source writes. */
static inline void oo2ref_pushpop (unsigned n)
{
	while (n--)
		__asm__ volatile ("push %%ax\n\tpop %%ax" : : : "memory");
}

#endif
