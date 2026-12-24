/*
 * borland.h: what Borland C++ 3.0 gave id's code, for the port's builds (docs/w1-host-plan.md, section 2).
 *
 * Every one of id's files is compiled with "-include borland.h", after the host build's rewrite has given id's
 * int, unsigned and long oocc's widths (tools/host16.py). id's own headers include Borland's (ALLOC.H, DOS.H,
 * IO.H, ...): those are empty files in the build's shim folder, and this header brings in the real ones.
 *
 * Borland's keywords go: there are no segments. A _seg pointer (a bare segment, which id's memory manager hands
 * out) is a plain pointer, so the places where id's code turns one into a number are changed in id's files, each
 * marked OO-2. The few library calls id makes that are not standard C are here, as id used them.
 */
#ifndef OO2_BORLAND_H
#define OO2_BORLAND_H

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <limits.h>
#include <math.h>

/* Borland's keywords */
#define far
#define huge
#define _seg
#define near
#define interrupt
#define __far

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

/* Borland's VALUES.H, at id's widths */
#define MAXINT  0x7fff
#define MAXLONG 0x7fffffffL

/* Borland's errno for a bad format (ID_CA's CA_FarRead) */
#ifndef EINVFMT
#define EINVFMT 11
#endif

/* The command line, which Borland's startup keeps in _argc and _argv (src/port/borland.c) */
extern int    _argc;
extern char **_argv;

/* Borland's far heap and its reports (src/port/borland.c) */
void          *farmalloc (unsigned long size);
void           farfree (void *block);
unsigned long  farcoreleft (void);
unsigned long  coreleft (void);

/* Borland's far string and memory calls are the plain ones */
#define _fmemcpy   memcpy
#define _fmemset   memset
#define _fmemcmp   memcmp
#define _fstrcpy   strcpy
#define _fstrlen   strlen
#define _fstrcat   strcat
#define _fstrnicmp strncasecmp
#define _fstricmp  strcasecmp
#define stricmp    strcasecmp
#define strnicmp   strncasecmp

/* Borland library calls that are not standard C (src/port/borland.c) */
long  filelength (int handle);
char *itoa (int value, char *string, int radix);
char *ltoa (long value, char *string, int radix);
char *ultoa (unsigned long value, char *string, int radix);
char *strlwr (char *s);

/* DIR.H's file search, which the menu uses to find saved games: there are none on the host */
struct ffblk { char ff_name[13]; };
#define FA_ARCH 0x20
int findfirst (const char *path, struct ffblk *f, int attrib);
int findnext (struct ffblk *f);

/* Borland's pseudo-registers and geninterrupt, as id calls the mouse driver and the BIOS through them
   (ID_IN.H's Mouse, WL_MENU.C, WL_MAIN.C): the platform answers what it has (src/port/borland.c). */
extern uint16_t _AX, _BX, _CX, _DX, _DI;
void geninterrupt (int n);

/* Borland's "asm pushf; asm cli" ... "asm popf" around what an interrupt handler changes: the platform's, as its
   handlers are (src/port/borland.c: the host has none) */
unsigned OO2_DisableInts (void);
void OO2_RestoreInts (unsigned flags);

/* DOS.H and BIOS.H calls id makes outside the hardware's files: free disk space before a save, the time of day
   for the jukebox's first song, the BIOS data area, the critical-error handler, a key wait in the debug keys */
struct diskfree_t { unsigned avail_clusters, total_clusters, bytes_per_sector, sectors_per_cluster; };
unsigned _dos_write (int handle, const void *buf, unsigned n, uint16_t *written);	/* id's unsigned */
unsigned _dos_getdiskfree (unsigned drive, struct diskfree_t *d);
struct dostime_t { unsigned char hour, minute, second, hsecond; };
void _dos_gettime (struct dostime_t *t);
unsigned char peekb (unsigned seg, unsigned off);
unsigned peek (unsigned seg, unsigned off);
void harderr (int (*handler) ());
int bioskey (int cmd);
void outportb (unsigned port, unsigned char value);
void clrscr (void);
void gotoxy (int x, int y);

/* The segment and offset of a pointer: there are none. id's code that builds or takes them apart is changed. */
#define FP_SEG(p) (oo2_noseg ("FP_SEG"), 0)
#define FP_OFF(p) (oo2_noseg ("FP_OFF"), 0)
#define MK_FP(s, o) (oo2_noseg ("MK_FP"), (void *)0)
void oo2_noseg (const char *what);

/*
 * Borland and oocc lay out structs with byte alignment, and id's structs are read from files and walked by size,
 * so they are packed. The system headers above keep their own layout. (Enums are as small as they fit, as
 * oocc's are: -fshort-enums, the owner's decision 4 on #6.)
 */
#pragma pack(1)

#include "oo2port.h"

#endif
