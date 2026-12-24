/*
 * findfile.c: Borland's findfirst and findnext, over the current folder, as id uses them: to find the game's data by
 * its extension (CheckForEpisodes) and the saved games (SetupSaveGames). A pattern is DOS's, '*' and '?', matched
 * without minding case. The names are found in sorted order, so no run depends on the folder's. The folder's names
 * are the platform's (OO2_FolderNames: src/host/files.c, src/oo2/files.c).
 */
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include "borland.h"

#define MAXNAMES 64

static char (*names)[13];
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
	int i, n;

	(void)attrib;
	nnames = next = 0;
	if (!names && (names = malloc (MAXNAMES * sizeof *names)) == NULL)	/* off the card's data bank */
		return -1;
	n = OO2_FolderNames (names, MAXNAMES);
	for (i = 0; i < n; i++)
		if (match (path, names[i]) && nnames++ != i)
			strcpy (names[nnames - 1], names[i]);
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
