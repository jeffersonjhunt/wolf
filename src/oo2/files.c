/*
 * files.c: the card's current folder, for findfirst and findnext (src/port/findfile.c), by OODOS's FS_READDIR. The
 * current folder is the bundle (src/oo2/main.c), where CheckForEpisodes finds the data.
 */
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <os.h>
#include "borland.h"

int OO2_FolderNames (const char *pattern, char (*names)[13], int max)
{
	char *path = malloc (256);
	struct fs_info *fi = malloc (sizeof *fi);		/* about 330 bytes: off the data bank */
	unsigned h;
	int n = 0;

	if (path && fi && getcwd (path, 256) && fs_open (path, FSO_READ, &h) == 0)
	{
		for (;;)
		{
			memset (fi, 0, sizeof *fi);
			fi->len = sizeof *fi;
			fi->handle = h;
			if (fs_readdir (fi) || n == max)
				break;
			if (strlen (fi->name) < 13 && fi->name[0] != '.' && OO2_FileMatch (pattern, fi->name))
				strcpy (names[n++], fi->name);
		}
		fs_close (h);
	}
	free (fi);
	free (path);
	return n;
}
