/* posix.c: the POSIX file calls id's code uses (open, creat, read, write, lseek, close, unlink), over OODOS's file group, on the
 * card. DOOM's src/oo2/posix.c (its D2), as it is: SDK 0.4.0's library still declares them in unistd.h and fcntl.h
 * but doesn't build them (unistd.h); its remove calls the library's own close, so remove is here too, and mkdir.
 * A descriptor is OODOS's handle plus 2, as the library's stdio numbers its own; 0 to 2 are the console's.
 *
 * read and write return an int, so one of more than 32,767 bytes comes back negative: id's big reads move onto
 * fs_read itself in W2's third pull request (the owner's "Big reads", 2026-12-24, on #11). */
#include <stdarg.h>
#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <os.h>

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

int __fastcall__ read (int fd, void* buf, unsigned count)
{
    unsigned	done;

    if (fd < 3 || fs_read ((unsigned)fd - 2, buf, count, &done))
	return -1;
    return (int)done;
}

int __fastcall__ write (int fd, const void* buf, unsigned count)
{
    unsigned	done;

    if (fd < 3 || fs_write ((unsigned)fd - 2, buf, count, &done))
	return -1;
    return (int)done;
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

/* id's save menu and debug files: the library's is in a module (misc.o) with its own close */
int __fastcall__ unlink (const char* name)
{
    return fs_delete (name) ? -1 : 0;
}
