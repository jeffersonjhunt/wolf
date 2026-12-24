/*
 * huff.c: CAL_HuffExpand's decoder (ID_CA.C's inline asm), in C, as the reference patch writes it
 * (reference/oo2ref.patch, S4), less the segments: it walks the tree's node numbers, not the near addresses id's
 * CAL_OptimizeNodes put in their place. test/host/hufftest.py checks it over every chunk of the game's graphics
 * against a decoder of its own.
 *
 * The bits are taken from each source byte lowest first; from the head node (254) each bit picks bit0 or bit1;
 * a value under 256 is a byte out, and the walk starts again at the head; one of 256 or more is the next node.
 * It stops when length bytes are out, as the asm does. (The asm loads the next source byte as soon as the last
 * bit of one is used; this loads it when its first bit is needed, so it never reads past the data.)
 *
 * OO2_HuffExpandHeld also stops when its source's held bytes are used up, and says how many bytes it put out: the
 * tile8 chunk holds fewer tiles than id's code expands it to, and is decoded only as far as its own bytes go
 * (S3's decision on #11), as tools/mkvgaexp.py expands it for the card.
 */
#include <stdint.h>

int32_t OO2_HuffExpandHeld (const unsigned char *source, uint32_t held, unsigned char *dest, int32_t length,
		const uint16_t *nodes)
{
	const uint16_t *head = nodes + 2 * 254;
	const uint16_t *node = head;
	unsigned bits, bit;
	uint16_t code;
	int32_t out = 0;

	if (length <= 0)
		return 0;
	bits = 0;
	bit = 0x100;
	for (;;)
	{
		if (bit == 0x100)
		{
			if (!held--)
				break;
			bits = *source++;
			bit = 1;
		}
		code = (bits & bit) ? node[1] : node[0];
		bit <<= 1;
		if (code >> 8)
		{
			node = nodes + 2 * (code - 256);
			continue;
		}
		dest[out++] = (unsigned char)code;
		node = head;
		if (out == length)
			break;
	}
	return out;
}

void OO2_HuffExpand (const unsigned char *source, unsigned char *dest, int32_t length, const uint16_t *nodes)
{
	OO2_HuffExpandHeld (source, 0xfffffffful, dest, length, nodes);
}
