/*
 * oo2ref_ca.h: helpers for the golden reference's ID_CA.C, ID_MM.C and ID_PM.C (oo2ref_lib.c), in place of
 * Borland inline assembly. id's files include it under OO2REF.
 */
#ifndef OO2REF_CA_H
#define OO2REF_CA_H

/* Borland's errno for a short read, which id's CA_FarRead sets ("user manager knows this is bad read"). */
#ifndef EINVFMT
#define EINVFMT 11
#endif

/* INT 21h AH=3Fh (read) or 40h (write) of count bytes at a far buffer. 0, or -1 with the DOS error in *ax. */
int oo2ref_dosrw (unsigned char ah, int handle, void __far *buf, unsigned count, unsigned *ax);

/* A call to the XMS driver's entry point with these registers; AX, BX and DX come back. */
struct oo2ref_xmsregs
{
	unsigned ax, bx, dx, si;
};
void oo2ref_xmscall (void __far *driver, struct oo2ref_xmsregs *r);

#endif
