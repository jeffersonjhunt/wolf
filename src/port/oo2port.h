/*
 * oo2port.h: the port's replacements for id's assembly and the machine, as id's changed files call them. Included
 * by borland.h, so before id's own headers: plain C types only. Each is marked OO-2 where id's code calls it.
 */
#ifndef OO2PORT_H
#define OO2PORT_H

#include <stdint.h>

/* The 8086's IDIV of a 32-bit number by a 16-bit one (src/port/fixed.c): DX:AX, the remainder in the high word
   and the quotient in the low, as id's inline asm left them */
uint32_t OO2_IDiv (int32_t num, int16_t div);

/* CAL_HuffExpand's decoder (src/port/huff.c): length bytes from source into dest, by id's Huffman tree, its 255
   nodes as pairs of 16-bit words (bit0, bit1): 0-255 a byte, 256 up the node 256 less */
void OO2_HuffExpand (const unsigned char *source, unsigned char *dest, int32_t length, const uint16_t *nodes);

/* The text screen id leaves on the way out: n bytes of characters and attributes, 80x25 */
void OO2_TextScreen (const unsigned char *text, unsigned n);

/* The drawing, which is the platform's (src/host: nothing, in W1) */
void OO2_ScalePost (void);                 /* WL_DRAW's ScalePost: postx, postwidth, postsource, wallheight */
void OO2_ClearView (unsigned ceiling);     /* WL_DRAW's VGAClearScreen */
void OO2_ShowPage (unsigned displayofs);   /* the CRTC's start address */

#endif
