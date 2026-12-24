/*
 * files.c: the host's current folder, for findfirst and findnext (src/port/findfile.c), and id's big transfers
 * (oo2port.h's OO2_FileRead and OO2_FileWrite, which on the card are OODOS's fs_read and fs_write).
 */
#include <dirent.h>
#include <string.h>
#include <unistd.h>
#include "borland.h"

int OO2_FolderNames (const char *pattern, char (*names)[13], int max)
{
	DIR *d = opendir (".");
	struct dirent *e;
	int n = 0;

	if (!d)
		return 0;
	while ((e = readdir (d)) != NULL && n < max)
		if (strlen (e->d_name) < 13 && e->d_name[0] != '.' && OO2_FileMatch (pattern, e->d_name))
			strcpy (names[n++], e->d_name);
	closedir (d);
	return n;
}

/* One read or write, its answer as the card's: the bytes moved, or -1 */
int32_t OO2_FileRead (int handle, void *dest, uint16_t length)
{
	ssize_t n = read (handle, dest, length);

	return n < 0 ? -1 : (int32_t)n;
}

int32_t OO2_FileWrite (int handle, const void *source, uint16_t length)
{
	ssize_t n = write (handle, source, length);

	return n < 0 ? -1 : (int32_t)n;
}
