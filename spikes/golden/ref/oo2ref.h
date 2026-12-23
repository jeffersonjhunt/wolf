/*
 * oo2ref.h: what Borland C++ 3.0 gave id's code and gcc-ia16 does not, for the golden reference build.
 * Every id source file is compiled with "-include oo2ref.h". Nothing here changes what the game does: it maps
 * Borland's keywords and library onto gcc-ia16's and libi86's.
 */
#ifndef OO2REF_H
#define OO2REF_H

#define _BORLANDC_SOURCE 1

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <math.h>
#include <time.h>
#include <limits.h>
#include <sys/stat.h>
#include <dos.h>
#include <i86.h>
#include <conio.h>
#include <bios.h>
#include <malloc.h>
#include <dir.h>

/* Borland's keywords. A _seg pointer (a bare segment) becomes a far pointer with offset 0. */
#define far       __far
#define huge      __far
#define _seg      __far
#define near
#define interrupt __interrupt __far

#ifndef O_BINARY
#define O_BINARY 0
#endif
#ifndef O_TEXT
#define O_TEXT 0
#endif
#ifndef S_IREAD
#define S_IREAD  S_IRUSR
#define S_IWRITE S_IWUSR
#endif

/* newlib's toupper and tolower macros declare a local of the argument's type, which fails for a far char. */
#undef toupper
#undef tolower

/* Borland's DIR.H file search, over libi86's _dos_findfirst. */
#define ffblk                 find_t
#define ff_name               name
#define FA_ARCH               _A_ARCH
#define findfirst(p, f, a)    _dos_findfirst ((p), (a), (f))
#define findnext(f)           _dos_findnext (f)

/* Borland's VALUES.H */
#ifndef MAXINT
#define MAXINT  0x7fff
#endif
#ifndef MAXLONG
#define MAXLONG 0x7fffffffL
#endif

/* The command line, which Borland's startup keeps in _argc and _argv. */
extern int    _argc;
extern char **_argv;

/* Borland's far heap and memory reports, over DOS's memory (oo2ref_lib.c). */
void __far     *farmalloc (unsigned long size);
void            farfree (void __far *block);
unsigned long   farcoreleft (void);
unsigned        coreleft (void);

/* Borland library calls libi86 lacks (oo2ref_lib.c). */
void            movedata (unsigned srcseg, unsigned srcoff, unsigned dstseg, unsigned dstoff, size_t n);
int             _fstrnicmp (const char __far *a, const char __far *b, size_t n);
long            filelength (int handle);
char           *itoa (int value, char *string, int radix);

/* Borland's segment and offset of a far pointer, and building one, as plain C. */
#undef MK_FP
#undef FP_SEG
#undef FP_OFF
#define MK_FP(s, o) ((void __far *)(((unsigned long)(unsigned)(s) << 16) | (unsigned)(o)))
#define FP_SEG(p)   ((unsigned)((unsigned long)(void __far *)(p) >> 16))
#define FP_OFF(p)   ((unsigned)(unsigned long)(void __far *)(p))

/* Borland's "asm pushf; asm cli" ... "asm popf": save the flags and disable interrupts, then restore them. */
static inline unsigned oo2ref_pushf_cli (void)
{
	unsigned f;
	__asm__ volatile ("pushf\n\tcli\n\tpop %0" : "=r" (f) : : "memory");
	return f;
}
static inline void oo2ref_popf (unsigned f)
{
	__asm__ volatile ("push %0\n\tpopf" : : "r" (f) : "memory");
}

/* A huge pointer (Borland normalises it so its offset stays under 16) moved on by n bytes. */
static inline void __far *oo2ref_huge_add (const void __far *p, unsigned long n)
{
	unsigned long lin = ((unsigned long)FP_SEG (p) << 4) + FP_OFF (p) + n;
	return MK_FP ((unsigned)(lin >> 4), (unsigned)(lin & 15));
}

/* A _seg pointer from a segment number, and the segment of a _seg pointer. */
#define OO2REF_SEGPTR(s) MK_FP ((s), 0)
#define OO2REF_SEGOF(p)  FP_SEG (p)

/*
 * Borland C++ 3.0 laid out structs with byte alignment (its default, -a-), and gcc-ia16 pads to words. id's
 * structs are written to files (CONFIG.WL6, saved games) and walked by size, so they are packed as Borland packed
 * them. The system headers above keep their own layout. (Enums are ints, as Borland's were: -fno-short-enums in
 * the Makefile.)
 */
#pragma pack(1)

#endif
