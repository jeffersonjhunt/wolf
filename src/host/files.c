/*
 * files.c: the host's current folder, for findfirst and findnext (src/port/findfile.c).
 */
#include <dirent.h>
#include <string.h>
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
