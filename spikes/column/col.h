/* S2: Wolfenstein 3D's scaled column, in C (the reference) and in 65816 assembly.
 *
 * A wall slice is a 64-texel texture column scaled to a height, centred on the view and clipped to it, as id's
 * compiled scalers draw it (WL_SCALE.C, BuildCompScale): texel s fills the rows from (s * h) >> 6 to
 * ((s + 1) * h) >> 6, less one, below the top row (viewheight - h) / 2, and only the rows 0 to viewheight - 1 are
 * written. dest is the column's top row in the view; a row is pitch bytes below the one above it.
 *
 * The assembly runs generated 65816 code, one scaler a height, as id's x86 code did: col_init builds them for a pitch
 * and a view height (the clip), as id's SetupScaling does for a view size. A height is even, from 2 to the set's
 * hmax: col_draw takes an odd one as the even one below it, 0 as 2 and one over hmax as hmax (id's ScalePost
 * clamps to its tallest scaler), and so does col_draw_c, so the two agree on every height. */
#ifndef COL_H
#define COL_H

#include <stdint.h>

#define COL_TEXELS 64u
#define COL_MAXH 512u           /* the tallest height a set can be built for */
#define COL_TEXDP 0u            /* the generated code's texture pointer: oocc's r0, the direct page's bytes 0-3 */
#define COL_BLOCKS 8u

struct colset {                 /* col.s reads the first three fields and the table at these offsets */
    uint16_t hmax;              /* 0: the tallest scaler, even */
    uint16_t pitch;             /* 2: bytes from a row to the one below */
    uint16_t vh;                /* 4: the view's height: the clip */
    uint8_t *scaler[COL_MAXH / 2u + 1u];        /* 6: height h's code at [h / 2]; [0] unused */
    uint8_t *block[COL_BLOCKS]; /* the memory the code is in, each block within one bank */
    uint16_t nblock;
    uint32_t bytes;             /* the code's size, all heights */
};

/* The C reference: id's scaler for height h (1 or more) and view height vh, step for step. */
void col_ref(uint8_t *dest, unsigned pitch, const uint8_t *tex, unsigned h, unsigned vh);

/* The height a set draws for h: even, 2 to hmax (above). */
unsigned col_norm(const struct colset *s, unsigned h);

/* Height h's scaler as 65816 code into out (or only its size, with out NULL); returns its size in bytes. The code
 * runs with A 8 bits and X and Y 16, DBR the destination's bank, X the destination's offset and the texture's address
 * at the direct page's COL_TEXDP; it changes A and Y and ends with RTL. */
unsigned col_gen(uint8_t *out, unsigned h, unsigned vh, unsigned pitch);

/* Builds a set: a scaler for each even height from 2 to hmax (hmax at most COL_MAXH), for this pitch and view
 * height. Returns 0, or 1 when there was no memory (the set is then empty, and col_free is still right). */
int col_init(struct colset *s, unsigned pitch, unsigned vh, unsigned hmax);
void col_free(struct colset *s);

/* One column: dest the column's top row, tex its 64 texels, h the height, s the set (the pitch and the clip). */
void col_draw_c(uint8_t *dest, const uint8_t *tex, unsigned h, const struct colset *s); /* col_ref, in C */
void col_draw(uint8_t *dest, const uint8_t *tex, unsigned h, const struct colset *s);   /* col.s: the scalers */
void col_loop(uint8_t *dest, const uint8_t *tex, unsigned h, const struct colset *s);   /* col.s: a loop */

/* col.s: len bytes (1 or more) from src to dst by MVN; neither run may cross a bank. */
void col_copy(uint8_t *dst, const uint8_t *src, unsigned len);

#endif
