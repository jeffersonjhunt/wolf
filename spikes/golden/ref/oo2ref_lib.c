/*
 * oo2ref_lib.c: the Borland C++ 3.0 library calls id's code uses that gcc-ia16's newlib and libi86 lack, for the
 * golden reference build (spikes/golden/README.md). None of them takes part in the game's logic: they hand id's
 * memory manager its memory, move bytes, and give the command line.
 */
#include "oo2ref_ca.h"

/*
 * The command line. Borland's startup sets _argc and _argv before main; id's main is "void main (void)" and reads
 * them. gcc-ia16's DOS startup builds __argv (libdos's dos-argv.o) before it runs the constructors, so a
 * constructor copies it here.
 */
extern char **__argv;
int    _argc;
char **_argv;

static void __attribute__ ((constructor)) oo2ref_args (void)
{
	_argv = __argv;
	for (_argc = 0; _argv && _argv[_argc]; _argc++)
		;
}

/*
 * coreleft: the free near heap in DGROUP, as Borland's (the space between the top of the heap and the stack). id's
 * MM_Startup mallocs all of it for its own blocks. newlib's sbrk stops short of the stack pointer by its own
 * margin; on top of that OO2REF_STACK bytes are kept for the stack.
 */
#ifndef OO2REF_STACK
#define OO2REF_STACK 2048u	/* not Borland's 4 KB: id's data and newlib leave no more; the demos' use is measured */
#endif

unsigned coreleft (void)
{
	unsigned sp, top, lo, hi;

	__asm__ volatile ("mov %%sp, %0" : "=r" (sp));
	top = (unsigned)sbrk (0);
	lo = 0;
	hi = sp > top + OO2REF_STACK ? sp - top - OO2REF_STACK : 0;
	while (lo < hi)		/* the largest block malloc will give (it adds its own overhead) */
	{
		unsigned m = lo + (hi - lo + 1) / 2;
		void *p = malloc (m);

		if (p)
		{
			free (p);
			lo = m;
		}
		else
			hi = m - 1;
	}
	if (lo < 0x400 + 16 + 256)	/* id's MM_Startup takes SAVENEARHEAP and an alignment off this, unchecked */
	{
		static const char msg[] = "oo2ref: the data segment is full: no near heap for id's memory manager\r\n";

		write (1, msg, sizeof msg - 1);
		write (2, msg, sizeof msg - 1);
		exit (1);
	}
	return lo;
}

/* The far heap: DOS's memory blocks (INT 21h AH=48h/49h). The block starts on a segment, at offset 0. */
void __far *farmalloc (unsigned long size)
{
	unsigned seg;
	unsigned long paras = (size + 15) >> 4;

	if (paras > 0xffffUL || _dos_allocmem ((unsigned)paras, &seg))
		return 0;
	return MK_FP (seg, 0);
}

void farfree (void __far *block)
{
	if (block)
		_dos_freemem (FP_SEG (block));
}

/* farcoreleft: the largest free DOS block, in bytes (AH=48h with BX=FFFFh answers it in BX). */
unsigned long farcoreleft (void)
{
	unsigned max = 0;

	if (_dos_allocmem (0xffff, &max) == 0)	/* can't happen below 1 MB, but give it back if it does */
	{
		_dos_freemem (max);
		return 0xffffUL << 4;
	}
	return (unsigned long)max << 4;
}

/* movedata: n bytes from srcseg:srcoff to dstseg:dstoff, forwards, a byte at a time as Borland's REP MOVSB. */
void movedata (unsigned srcseg, unsigned srcoff, unsigned dstseg, unsigned dstoff, size_t n)
{
	unsigned char __far *s = MK_FP (srcseg, srcoff);
	unsigned char __far *d = MK_FP (dstseg, dstoff);

	while (n--)
		*d++ = *s++;
}

/* _fstrnicmp: compare at most n characters, ignoring case. */
int _fstrnicmp (const char __far *a, const char __far *b, size_t n)
{
	while (n--)
	{
		int ca = tolower ((unsigned char)*a++), cb = tolower ((unsigned char)*b++);

		if (ca != cb)
			return ca - cb;
		if (!ca)
			break;
	}
	return 0;
}

/* filelength: the length of an open file, by seeking to its end and back (INT 21h AH=42h, as Borland's). */
long filelength (int handle)
{
	long here = lseek (handle, 0L, SEEK_CUR), end;

	if (here == -1L)
		return -1L;
	end = lseek (handle, 0L, SEEK_END);
	lseek (handle, here, SEEK_SET);
	return end;
}

/* DOS read and write of a far buffer (INT 21h AH=3Fh/40h), for CA_FarRead and CA_FarWrite. */
int oo2ref_dosrw (unsigned char ah, int handle, void __far *buf, unsigned count, unsigned *ax)
{
	union REGS r;
	struct SREGS s;

	segread (&s);
	r.h.ah = ah;
	r.x.bx = handle;
	r.x.cx = count;
	r.x.dx = FP_OFF (buf);
	s.ds = FP_SEG (buf);
	int86x (0x21, &r, &r, &s);
	*ax = r.x.ax;
	return r.x.cflag ? -1 : 0;
}

/*
 * A call to the XMS driver's far entry point, with AX, BX, DX and SI loaded and the answer's AX, BX and DX
 * returned: id's XMS_CALL and its "call [DWORD PTR XMSaddr]".
 */
void oo2ref_xmscall (void __far *driver, struct oo2ref_xmsregs *r)
{
	unsigned ax = r->ax, bx = r->bx, dx = r->dx, si = r->si;

	__asm__ volatile ("lcall *%4"
			  : "+a" (ax), "+b" (bx), "+d" (dx), "+S" (si)
			  : "m" (driver)
			  : "cx", "memory", "cc");
	r->ax = ax;
	r->bx = bx;
	r->dx = dx;
}

/* id's Mouse(x): INT 33h with AX=x. The registers it answers in, which id read as _BX, _CX and _DX, are kept. */
union REGS oo2ref_mouseregs;

void oo2ref_mouse (unsigned ax)
{
	oo2ref_mouseregs.x.ax = ax;
	int86 (0x33, &oo2ref_mouseregs, &oo2ref_mouseregs);
}

/* Borland's creat (IO.H): create or truncate a file for writing, in binary. Only id's save game calls it. */
int creat (const char *path, mode_t mode)
{
	return open (path, O_CREAT | O_TRUNC | O_WRONLY | O_BINARY, mode);
}

/*
 * printf, fprintf and sprintf, small. newlib's bring about 2 KB of locale and wide-character tables into the data
 * segment, which id's data already all but fills. id calls them only for error and debug messages (Quit's text,
 * MM_DumpData, the debug keys), never in a demo. These handle what those messages use: %d %i %u %x %X %p %s %c %%,
 * the '-' and '0' flags, a width, and the 'l' size.
 */
#include <stdarg.h>

static int oo2ref_vformat (char *out, const char *fmt, va_list ap)
{
	char *o = out;

	for (; *fmt; fmt++)
	{
		char num[12], *s;
		int left = 0, zero = 0, width = 0, lng = 0, n = 0, neg = 0, base = 10, upper = 0;
		unsigned long v;

		if (*fmt != '%')
		{
			*o++ = *fmt;
			continue;
		}
		fmt++;
		for (;; fmt++)
			if (*fmt == '-') left = 1;
			else if (*fmt == '0') zero = 1;
			else break;
		while (*fmt >= '0' && *fmt <= '9')
			width = width * 10 + *fmt++ - '0';
		if (*fmt == 'l')
		{
			lng = 1;
			fmt++;
		}
		switch (*fmt)
		{
		case 's':
			s = va_arg (ap, char *);
			n = strlen (s);
			break;
		case 'c':
			num[0] = (char)va_arg (ap, int);
			s = num;
			n = 1;
			break;
		case 'd': case 'i':
			if (lng)
			{
				long x = va_arg (ap, long);
				neg = x < 0;
				v = neg ? -(unsigned long)x : (unsigned long)x;
			}
			else
			{
				int x = va_arg (ap, int);
				neg = x < 0;
				v = neg ? -(unsigned)x : (unsigned)x;
			}
			goto digits;
		case 'X':
			upper = 1;
			/* fall through */
		case 'x': case 'p':
			base = 16;
			/* fall through */
		case 'u':
			v = lng ? va_arg (ap, unsigned long) : va_arg (ap, unsigned);
		digits:
			s = num + sizeof num;
			do
			{
				*--s = (upper ? "0123456789ABCDEF" : "0123456789abcdef")[v % base];
				v /= base;
			} while (v);
			if (neg)
				*--s = '-';
			n = num + sizeof num - s;
			break;
		case '%':
			s = "%";
			n = 1;
			break;
		default:
			s = "";
			if (!*fmt)
				fmt--;
			break;
		}
		if (!left)
			for (; width > n; width--)
				*o++ = zero ? '0' : ' ';
		memcpy (o, s, n);
		o += n;
		for (; width > n; width--)
			*o++ = ' ';
	}
	*o = 0;
	return o - out;
}

int sprintf (char *out, const char *fmt, ...)
{
	va_list ap;
	int n;

	va_start (ap, fmt);
	n = oo2ref_vformat (out, fmt, ap);
	va_end (ap);
	return n;
}

static int oo2ref_vwrite (int fd, const char *fmt, va_list ap)
{
	char buf[256];
	int n = oo2ref_vformat (buf, fmt, ap);
	char *p;

	for (p = buf; *p; p++)		/* text mode, as Borland's console and "w" files */
		if (*p == '\n')
			write (fd, "\r", 1), write (fd, p, 1);
		else
			write (fd, p, 1);
	return n;
}

int printf (const char *fmt, ...)
{
	va_list ap;
	int n;

	va_start (ap, fmt);
	n = oo2ref_vwrite (1, fmt, ap);
	va_end (ap);
	return n;
}

int fprintf (FILE *f, const char *fmt, ...)
{
	va_list ap;
	int n;

	fflush (f);
	va_start (ap, fmt);
	n = oo2ref_vwrite (fileno (f), fmt, ap);
	va_end (ap);
	return n;
}

/*
 * The stack's depth: oo2ref_stack_paint fills the free space below the stack with a pattern, and oo2ref_stack_depth
 * finds how far down it has been written since: the deepest the stack went, counted from the top of the data
 * segment (the stack starts at 64 KB).
 */
#define OO2REF_PAINT 0x5a

void oo2ref_stack_paint (void)
{
	unsigned sp, p;

	__asm__ volatile ("mov %%sp, %0" : "=r" (sp));
	for (p = (unsigned)sbrk (0); p < sp - 64; p++)
		*(volatile unsigned char *)p = OO2REF_PAINT;
}

unsigned oo2ref_stack_depth (void)
{
	unsigned p = (unsigned)sbrk (0);

	while (*(volatile unsigned char *)p == OO2REF_PAINT)
		p++;
	return (unsigned)(0x10000UL - p);
}

unsigned oo2ref_stack_room (void)
{
	return (unsigned)(0x10000UL - (unsigned)sbrk (0));
}
