/* oosay.c: printf, vprintf and puts on the card, so a test on COM1 sees what they print. DOOM's src/oo2/oosay.c (its
 * #41), with puts added, which id's Quit prints its message with. DOOM's notes:
 *
 * From OODOS 2.13 COM1 is a terminal of its own, and doesn't show what a program on the screen prints. An ESC _
 * string, which the screen never shows, is sent to COM1 as well (OODOS's Programmer's Guide, chapter 3, CON_WRITE's
 * escape codes; the SDK's starter, say()). So each printf here prints its text, then the same text again as an
 * ESC _ string. Each line goes to COM1 whole, in one ESC _ string, when its newline is printed: a line printed in
 * pieces (I_Error prints "Error: ", the message, then the newline) reaches COM1 as one, so a test's "fail Error: R_"
 * can match it. Each string ends with its newline. COM1 gets what the screen shows, a line at a time.
 *
 * They replace the library's: the library has each in an object of its own (printf.o, vprintf.o, puts.o), which
 * the linker leaves out once the program defines the name. So id's files are unchanged, and oocc still checks every
 * call's format, which it does by the function's name. Only printf, vprintf and puts come here: what goes to
 * stderr or putchar shows on the screen only.
 *
 * The text and the line are kept in buffers from the heap, not the data bank, which is nearly full; a longer text is
 * cut at SAYMAX - 1 bytes, and a longer line is sent in pieces. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

#define SAYMAX 512

static char *text, *line;
static int used;

/* The line so far, to COM1 as one ESC _ string */
static void send(void)
{
    fputs("\033_", stdout);
    fwrite(line, 1, used, stdout);
    fputs("\n\033\\", stdout);
    used = 0;
}

int vprintf(const char *format, va_list arg)
{
    const char *p;
    int n;

    if (!text) {
        text = malloc(SAYMAX);
        line = malloc(SAYMAX);
        if (!text || !line)
            return -1;
    }
    n = vsnprintf(text, SAYMAX, format, arg);
    fputs(text, stdout);
    for (p = text; *p; p++) {
        if (*p == '\n') {
            send();
            continue;
        }
        line[used++] = *p;
        if (used == SAYMAX)
            send();
    }
    fflush(stdout);
    return n;
}

int puts(const char *s)
{
    return printf("%s\n", s) < 0 ? EOF : 1;
}

int printf(const char *format, ...)
{
    va_list arg;
    int n;

    va_start(arg, format);
    n = vprintf(format, arg);
    va_end(arg);
    return n;
}
