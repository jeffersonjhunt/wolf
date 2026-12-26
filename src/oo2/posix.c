/* posix.c: the POSIX file calls id's code uses (open, creat, read, write, lseek, close, unlink), over OODOS's file group, on the
 * card. DOOM's src/oo2/posix.c (its D2), as it was: SDK 0.4.0's library declared them in unistd.h and fcntl.h but
 * didn't build them. From SDK 0.7.0 (oocc 1.13) oodos.lib builds read, write, lseek, unlink, mkdir, rmdir, open and
 * close itself, on one set of descriptors with stdio (oocc#174), and creat is still only declared; the port keeps its
 * own, which the link takes before the library's, with the library's types: read and write return ssize_t, a long
 * (oocc#178). On 0.4.0 the library's remove called its own close, and its unlink was in a module (misc.o) with its
 * own close, so remove, unlink and mkdir are here too. On 0.7.0 unlink is a module of its own and remove imports
 * only unlink (and stdio's list of open files); the port still keeps its own three, as DOOM's, each one call of
 * OODOS's (fs_delete, fs_mkdir), so that all of id's file calls are this file's.
 * A descriptor is OODOS's handle plus 2, as the library's stdio numbers its own; 0 to 2 are the console's.
 *
 * id's big transfers don't use read and write: they call OO2_FileRead and OO2_FileWrite (oo2port.h), which are
 * OODOS's fs_read and fs_write with their unsigned count, one call of up to 65,535 bytes (the owner's "Big reads",
 * 2026-12-24, on #11; review finding P1). */
#include <stdarg.h>
#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <os.h>
#include "oo2port.h"

int open (const char* name, int flags, ...)
{
    unsigned	mode = 0;
    unsigned	h;

    if ((flags & O_RDWR) == O_RDWR)
	mode = FSO_READ | FSO_WRITE;
    else if (flags & O_WRONLY)
	mode = FSO_WRITE;
    else
	mode = FSO_READ;
    if (flags & O_CREAT)
	mode |= FSO_CREATE;
    if (flags & O_TRUNC)
	mode |= FSO_TRUNC;
    if (flags & O_EXCL)
	mode |= FSO_EXCL;
    if (flags & O_APPEND)
	mode |= FSO_APPEND;
    if (fs_open (name, mode, &h))
	return -1;
    return (int)h + 2;
}

/* id's save menu (W10's) */
int __fastcall__ creat (const char* name, unsigned mode)
{
    (void)mode;
    return open (name, O_CREAT | O_TRUNC | O_WRONLY);
}

int __fastcall__ close (int fd)
{
    if (fd < 3)
	return fd < 0 ? -1 : 0;
    return fs_close ((unsigned)fd - 2) ? -1 : 0;
}

ssize_t __fastcall__ read (int fd, void* buf, unsigned count)
{
    unsigned	done;

    if (fd < 3 || fs_read ((unsigned)fd - 2, buf, count, &done))
	return -1;
    return (ssize_t)done;
}

ssize_t __fastcall__ write (int fd, const void* buf, unsigned count)
{
    unsigned	done;

    if (fd < 3 || fs_write ((unsigned)fd - 2, buf, count, &done))
	return -1;
    return (ssize_t)done;
}

off_t __fastcall__ lseek (int fd, off_t offset, int whence)
{
    unsigned long	pos;
    unsigned	w;

    w = whence == SEEK_CUR ? FSS_CUR : whence == SEEK_END ? FSS_END : FSS_SET;
    if (fd < 3 || fs_seek ((unsigned)fd - 2, offset, w, &pos))
	return -1;
    return (off_t)pos;
}

int mkdir (const char* name, ...)
{
    return fs_mkdir (name) ? -1 : 0;
}

int remove (const char* name)
{
    return fs_delete (name) ? -1 : 0;
}

/* id's save menu and debug files: on 0.4.0 the library's was in a module (misc.o) with its own close (above) */
int __fastcall__ unlink (const char* name)
{
    return fs_delete (name) ? -1 : 0;
}

/* id's big transfers (oo2port.h): one fs_read or fs_write of up to 65,535 bytes, DMA from end to end */
int32_t OO2_FileRead (int handle, void* dest, uint16_t length)
{
    unsigned	done;

    if (handle < 3 || fs_read ((unsigned)handle - 2, dest, length, &done))
	return -1;
    return done;
}

int32_t OO2_FileWrite (int handle, const void* source, uint16_t length)
{
    unsigned	done;

    if (handle < 3 || fs_write ((unsigned)handle - 2, source, length, &done))
	return -1;
    return done;
}
