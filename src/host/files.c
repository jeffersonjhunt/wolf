/*
 * files.c: Borland's findfirst and findnext, over the host's current folder, as id uses them: to find the game's
 * data by its extension (CheckForEpisodes) and the saved games (SetupSaveGames). A pattern is DOS's, '*' and '?',
 * matched without minding case. The names are found in sorted order, so no run depends on the folder's.
 */
#include <dirent.h>
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include "borland.h"

static char names[64][13];
static int nnames, next;

static int match (const char *p, const char *s)
{
	for (; *p; p++, s++)
	{
		if (*p == '*')
		{
			for (;; s++)
			{
				if (match (p + 1, s))
					return 1;
				if (!*s)
					return 0;
			}
		}
		if (!*s || (*p != '?' && toupper ((unsigned char)*p) != toupper ((unsigned char)*s)))
			return 0;
	}
	return !*s;
}

static int cmp (const void *a, const void *b)
{
	return strcmp (a, b);
}

int findfirst (const char *path, struct ffblk *f, int attrib)
{
	DIR *d = opendir (".");
	struct dirent *e;

	(void)attrib;
	nnames = next = 0;
	if (!d)
		return -1;
	while ((e = readdir (d)) != NULL && nnames < 64)
		if (strlen (e->d_name) < 13 && e->d_name[0] != '.' && match (path, e->d_name))
			strcpy (names[nnames++], e->d_name);
	closedir (d);
	qsort (names, nnames, sizeof names[0], cmp);
	return findnext (f);
}

int findnext (struct ffblk *f)
{
	if (next >= nnames)
		return -1;
	strcpy (f->ff_name, names[next++]);
	return 0;
}
