/*
 * hufftest.c: the port's Huffman decoder (src/port/huff.c) over every chunk of the game's graphics.
 *
 *   hufftest VGAHEAD VGAGRAPH VGADICT OUT     decodes each chunk, as CAL_ExpandGrChunk sizes it, into OUT
 *
 * OUT holds, for each chunk with data, its number and decoded length (two little-endian 32-bit words) and the
 * bytes. test/host/hufftest.py decodes the chunks with its own decoder and compares. OUT is made from the game
 * data: it goes in build/, never in the repo.
 */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>

void OO2_HuffExpand (const unsigned char *source, unsigned char *dest, int32_t length, const uint16_t *nodes);

#define STARTTILE8 135			/* GFXV_WL6.H's: the one chunk of tile8s, its size implicit */
#define STARTEXTERNS 136
#define NUMTILE8 72

static unsigned char *slurp (const char *path, long *n)
{
	FILE *f = fopen (path, "rb");
	unsigned char *b;

	if (!f || fseek (f, 0, SEEK_END) || (*n = ftell (f)) < 0 || fseek (f, 0, SEEK_SET))
	{
		perror (path);
		exit (1);
	}
	b = malloc (*n + 1);
	if (!b || fread (b, 1, *n, f) != (size_t)*n)
	{
		perror (path);
		exit (1);
	}
	fclose (f);
	return b;
}

static void put32 (FILE *f, uint32_t v)
{
	putc (v & 0xff, f), putc ((v >> 8) & 0xff, f), putc ((v >> 16) & 0xff, f), putc (v >> 24, f);
}

int main (int argc, char **argv)
{
	long nh, ng, nd, chunk, chunks, done = 0;
	unsigned char *head, *graph, *dict, *out;
	uint16_t nodes[255 * 2];
	FILE *f;
	int i;

	if (argc != 5)
	{
		fprintf (stderr, "usage: hufftest VGAHEAD VGAGRAPH VGADICT OUT\n");
		return 2;
	}
	head = slurp (argv[1], &nh);
	graph = slurp (argv[2], &ng);
	dict = slurp (argv[3], &nd);
	if (nd < (long)sizeof nodes || nh % 3)		/* id reads the first 255 nodes (CAL_SetupGrFile) */
	{
		fprintf (stderr, "hufftest: VGADICT is %ld bytes, VGAHEAD %ld\n", nd, nh);
		return 1;
	}
	for (i = 0; i < 255 * 2; i++)
		nodes[i] = dict[2 * i] | dict[2 * i + 1] << 8;
	chunks = nh / 3 - 1;
	f = fopen (argv[4], "wb");
	if (!f)
	{
		perror (argv[4]);
		return 1;
	}
	for (chunk = 0; chunk < chunks; chunk++)
	{
		long pos = head[3 * chunk] | head[3 * chunk + 1] << 8 | (long)head[3 * chunk + 2] << 16;
		long next, len;
		const unsigned char *src;

		if (pos == 0xffffff)
			continue;					/* a sparse chunk */
		for (i = chunk + 1; ; i++)
		{
			next = head[3 * i] | head[3 * i + 1] << 8 | (long)head[3 * i + 2] << 16;
			if (next != 0xffffff)
				break;
		}
		if (next <= pos || next > ng)
		{
			fprintf (stderr, "hufftest: chunk %ld: at %ld, next at %ld\n", chunk, pos, next);
			return 1;
		}
		src = graph + pos;
		if (chunk >= STARTTILE8 && chunk < STARTEXTERNS)
			len = 64 * NUMTILE8;
		else
		{
			len = src[0] | src[1] << 8 | (long)src[2] << 16 | (long)src[3] << 24;
			src += 4;
		}
		out = calloc (1, len + 1);
		OO2_HuffExpand (src, out, len, nodes);
		put32 (f, chunk), put32 (f, len);
		fwrite (out, 1, len, f);
		free (out);
		done++;
	}
	if (fclose (f))
	{
		perror (argv[4]);
		return 1;
	}
	printf ("hufftest: %ld chunks decoded\n", done);
	return done == 0;
}
