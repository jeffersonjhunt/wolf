/* S3: reading Wolfenstein 3D's data on the OO-2.
 *
 * The .WL6 files are on WOLF:, a read-only OOFS volume of their own, mounted at boot. This reads, as id's code does
 * (ID_PM.C, ID_CA.C), every VSWAP page (the walls, the sprites and the digitised sounds), all 60 maps from
 * GAMEMAPS/MAPHEAD (Carmack, then RLEW) and every graphics chunk from VGAGRAPH/VGAHEAD/VGADICT (Huffman). It prints
 * a CRC-32 of each decoded item, in the order wolfdata.py prints them on the host, and the times of the measured
 * steps. "s3: FAIL ..." on any error, including data that would take a decoder outside its buffers.
 *
 * What it prints goes to the screen and to COM1, as an ESC _ string a line (DOOM's oosay.c: from OODOS 2.13 COM1
 * doesn't show what a program prints on the screen). */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <os.h>

#define DIR         "WOLF:/"
#define PAGE        4096u
#define NUMMAPS     60u
#define PLANES      3u
#define PLANESIZE   8192u           /* 64 x 64 words */
#define NUMCHUNKS   149u
#define STARTTILE8  135u
#define STARTEXTERN 136u
#define NUMTILE8    72u
#define NEARTAG     0xA7u
#define FARTAG      0xA8u
#define CYCLES_MS   10230UL         /* 10.23 MHz */
#define BIGBUF      65280u          /* 255 pages: the largest chunk, compressed or expanded, fits in one bank */

struct node { uint16_t bit0, bit1; };
struct maphead {                    /* ID_CA.H's maptype */
    int32_t planestart[3];
    uint16_t planelength[3];
    uint16_t width, height;
    char name[16];
};

static uint32_t crctab[256];
static char line[160];

/* ---- Output ----------------------------------------------------------------------------------------------------- */

static void say(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(line, sizeof line, fmt, ap);
    va_end(ap);
    fputs(line, stdout);
    fputs("\033_", stdout);         /* the same line to COM1 */
    fputs(line, stdout);
    fputs("\033\\", stdout);
    fflush(stdout);
}

static int fail(const char *what, unsigned e)
{
    say("s3: FAIL %s: error %u\n", what, e);
    return 0;
}

static uint32_t crc32(const uint8_t *p, unsigned n)
{
    uint32_t c = 0xFFFFFFFFUL;
    while (n--)
        c = crctab[(uint8_t)c ^ *p++] ^ (c >> 8);
    return c ^ 0xFFFFFFFFUL;
}

static unsigned long cycles(unsigned long ms, unsigned runs)
{
    return ms * CYCLES_MS / runs;
}

/* ---- Files ------------------------------------------------------------------------------------------------------ */

static int open_file(const char *name, unsigned *fh)
{
    char path[24];
    unsigned e;
    strcpy(path, DIR);
    strcat(path, name);
    if ((e = fs_open(path, FSO_READ, fh)) != 0)
        return fail(path, e);
    return 1;
}

/* n bytes at pos to buf: one read; buf is within one bank and n is at most BIGBUF. */
static int readat(unsigned fh, unsigned long pos, void *buf, unsigned n)
{
    unsigned e, done;
    if ((e = fs_seek(fh, (long)pos, FSS_SET, 0)) != 0)
        return fail("seek", e);
    while (n) {                     /* FS_READ's limit: 32 KB a read */
        unsigned k = n > 32768u ? 32768u : n;
        if ((e = fs_read(fh, buf, k, &done)) != 0 || done != k)
            return fail("read", e ? e : 1u);
        buf = (uint8_t *)buf + k;
        n -= k;
    }
    return 1;
}

static unsigned long file_size(unsigned fh)
{
    unsigned long end;
    if (fs_seek(fh, 0, FSS_END, &end) != 0)
        return 0;
    return end;
}

/* ---- The decoders: id's C, with bounds checks ------------------------------------------------------------------ */

/* CAL_CarmackExpand: expanded bytes of words into dst from n bytes at src. 0 if the data leaves its buffers. */
static int carmack(const uint8_t *src, unsigned n, uint16_t *dst, unsigned expanded)
{
    const uint8_t *end = src + n;
    uint16_t *out = dst, *copy;
    unsigned length = expanded / 2, ch, count, offset;

    while (length) {
        if (src + 2 > end) return 0;
        ch = *(const uint16_t *)src;
        src += 2;
        count = ch & 0xFFu;
        if ((ch >> 8) == NEARTAG || (ch >> 8) == FARTAG) {
            if (!count) {           /* a word whose high byte is a tag */
                if (src >= end) return 0;
                *out++ = ch | *src++;
                --length;
                continue;
            }
            if ((ch >> 8) == NEARTAG) {
                if (src >= end) return 0;
                offset = *src++;
                if (offset > (unsigned)(out - dst) || offset == 0) return 0;
                copy = out - offset;
            } else {
                if (src + 2 > end) return 0;
                offset = *(const uint16_t *)src;
                src += 2;
                if (offset >= (unsigned)(out - dst)) return 0;
                copy = dst + offset;
            }
            if (count > length) return 0;
            length -= count;
            while (count--)
                *out++ = *copy++;
        } else {
            *out++ = ch;
            --length;
        }
    }
    return 1;
}

/* CA_RLEWexpand: size bytes of words into dst from n words at src. */
static int rlew(const uint16_t *src, unsigned n, uint16_t *dst, unsigned size, uint16_t tag)
{
    const uint16_t *end = src + n;
    uint16_t *out = dst, *stop = dst + size / 2, v;
    unsigned count;
    while (out < stop) {
        if (src >= end) return 0;
        v = *src++;
        if (v != tag)
            *out++ = v;
        else {
            if (src + 2 > end) return 0;
            count = *src++;
            v = *src++;
            if (count > (unsigned)(stop - out)) return 0;
            while (count--)
                *out++ = v;
        }
    }
    return 1;
}

static struct node *dict;

/* CAL_HuffExpand: up to length bytes into dst from n bytes at src; the bytes made, or 0xFFFF for a bad node. */
static unsigned huff(const uint8_t *src, unsigned n, uint8_t *dst, unsigned length)
{
    const struct node *head = dict + 254, *nd = head;
    unsigned made = 0, v;
    uint8_t b, bit;
    if (!length) return 0;
    while (n--) {
        b = *src++;
        for (bit = 1; bit; bit <<= 1) {
            v = (b & bit) ? nd->bit1 : nd->bit0;
            if (v < 256u) {
                dst[made++] = (uint8_t)v;
                if (made == length) return made;
                nd = head;
            } else {
                if (v > 256u + 254u) return 0xFFFFu;
                nd = dict + (v - 256u);
            }
        }
    }
    return made;                    /* the source ran out: only the tile8 chunk may */
}

/* ---- VSWAP ------------------------------------------------------------------------------------------------------ */

static unsigned vfh, npages, sprstart, sndstart;
static uint32_t *voffs;
static uint16_t *vlens;
static uint8_t *page;

static int vswap(void)
{
    uint16_t head[3];
    unsigned i, pg, ndigi;
    unsigned long vsize, t0;
    uint16_t *list;

    if (!open_file("VSWAP.WL6", &vfh) || !readat(vfh, 0, head, 6)) return 0;
    npages = head[0]; sprstart = head[1]; sndstart = head[2];
    vsize = file_size(vfh);
    if (npages < 2 || npages > 2000u || sprstart > sndstart || sndstart >= npages)
        return fail("VSWAP's header", 0);
    voffs = malloc(npages * 4u);
    vlens = malloc(npages * 2u);
    page = malloc(PAGE);
    if (!voffs || !vlens || !page) return fail("no memory for VSWAP", 0);
    if (!readat(vfh, 6, voffs, npages * 4u) || !readat(vfh, 6UL + npages * 4UL, vlens, npages * 2u)) return 0;
    for (i = 0; i < npages; ++i)
        if (vlens[i] > PAGE || voffs[i] + vlens[i] > vsize)
            return fail("a VSWAP page past the file's end or over 4 KB", i);

    /* SDL_SetupDigi: the last page lists each sound's start page and length */
    if (!readat(vfh, voffs[npages - 1], page, vlens[npages - 1])) return 0;
    memset(page + vlens[npages - 1], 0, PAGE - vlens[npages - 1]);
    list = (uint16_t *)page;
    for (pg = sndstart, ndigi = 0; ndigi < PAGE / 4u; ++ndigi) {
        if (pg >= npages - 1) break;
        pg += (list[2 * ndigi + 1] + (PAGE - 1)) / PAGE;
    }
    say("s3: vswap %u pages %u sprites %u sounds %u digi\n", npages, sprstart, sndstart, ndigi);

    t0 = tm_ms();
    for (i = 0; i < npages; ++i) {
        if (!readat(vfh, voffs[i], page, vlens[i])) return 0;
        say("s3: page %u %u %08lX\n", i, vlens[i], (unsigned long)crc32(page, vlens[i]));
    }
    say("s3: time all %u pages read and CRCd (and printed) %lu ms\n", npages, tm_ms() - t0);

    /* The measure: a wall page's read, 200 times (it is stored as it is drawn: nothing to expand) */
    t0 = tm_ms();
    for (i = 0; i < 200u; ++i)
        if (!readat(vfh, voffs[i % sprstart], page, PAGE)) return 0;
    t0 = tm_ms() - t0;
    say("s3: time wall page seek+read 4096 bytes: 200 runs %lu ms, %lu cycles a page\n", t0, cycles(t0, 200));
    return 1;
}

/* ---- Maps ------------------------------------------------------------------------------------------------------- */

static unsigned mfh;
static uint16_t rlewtag;
static int32_t mapofs[100];
static uint8_t *comp;               /* a plane as stored */
static uint16_t *carm;              /* after Carmack */
static uint16_t *plane[PLANES];     /* after RLEW */
static unsigned long gmsize;

#define CARMMAX 16384u

static int map_head(unsigned m, struct maphead *h)
{
    unsigned p;
    if (mapofs[m] <= 0 || (unsigned long)mapofs[m] + sizeof *h > gmsize) return fail("a map's header", m);
    if (!readat(mfh, (unsigned long)mapofs[m], h, sizeof *h)) return 0;
    if (h->width != 64u || h->height != 64u) return fail("a map that isn't 64 x 64", m);
    for (p = 0; p < PLANES; ++p)
        if (h->planelength[p] < 4u || h->planelength[p] > CARMMAX
            || h->planestart[p] < 0 || (unsigned long)h->planestart[p] + h->planelength[p] > gmsize)
            return fail("a map's plane", m);
    return 1;
}

static int map_read(const struct maphead *h, unsigned p)
{
    return readat(mfh, (unsigned long)h->planestart[p], comp, h->planelength[p]);
}

static int map_expand(const struct maphead *h, unsigned p)
{
    unsigned expanded = *(uint16_t *)comp;
    if (expanded < 2u || expanded > CARMMAX
        || !carmack(comp + 2, h->planelength[p] - 2u, carm, expanded)
        || !rlew(carm + 1, expanded / 2u - 1u, plane[p], PLANESIZE, rlewtag))
        return fail("a plane that doesn't expand", p);
    return 1;
}

static int map_load(unsigned m)
{
    struct maphead h;
    unsigned p;
    if (!map_head(m, &h)) return 0;
    for (p = 0; p < PLANES; ++p)
        if (!map_read(&h, p) || !map_expand(&h, p)) return 0;
    return 1;
}

/* A map's read, its expansion, and both together, each runs times. */
static int map_time(unsigned m, unsigned runs)
{
    struct maphead h;
    unsigned r, p, bytes;
    unsigned long t0, rd, ex, all;
    if (!map_head(m, &h)) return 0;
    bytes = h.planelength[0] + h.planelength[1] + h.planelength[2];
    t0 = tm_ms();
    for (r = 0; r < runs; ++r)
        if (!map_load(m)) return 0;
    all = tm_ms() - t0;
    t0 = tm_ms();
    for (r = 0; r < runs; ++r)
        for (p = 0; p < PLANES; ++p)
            if (!map_read(&h, p)) return 0;
    rd = tm_ms() - t0;
    if (!map_read(&h, 0)) return 0;
    t0 = tm_ms();
    for (r = 0; r < runs; ++r)
        if (!map_expand(&h, 0)) return 0;
    ex = tm_ms() - t0;
    say("s3: time map %u (%u bytes stored): header+read+expand %lu cycles; read %lu; plane 0 expand %lu (%u runs)\n",
        m, bytes, cycles(all, runs), cycles(rd, runs), cycles(ex, runs), runs);
    return 1;
}

static int maps(void)
{
    unsigned fh, m, p, big = 0, bigsize = 0;
    unsigned long t0;
    struct maphead h;

    if (!open_file("MAPHEAD.WL6", &fh) || !readat(fh, 0, &rlewtag, 2) || !readat(fh, 2, mapofs, sizeof mapofs)) return 0;
    fs_close(fh);
    if (!open_file("GAMEMAPS.WL6", &mfh)) return 0;
    gmsize = file_size(mfh);
    comp = malloc(CARMMAX);
    carm = malloc(CARMMAX);
    for (p = 0; p < PLANES; ++p)
        plane[p] = malloc(PLANESIZE);
    if (!comp || !carm || !plane[0] || !plane[1] || !plane[2]) return fail("no memory for the maps", 0);

    t0 = tm_ms();
    for (m = 0; m < NUMMAPS; ++m) {
        if (!map_head(m, &h)) return 0;
        if (h.planelength[0] + h.planelength[1] + h.planelength[2] > bigsize) {
            bigsize = h.planelength[0] + h.planelength[1] + h.planelength[2];
            big = m;
        }
        if (!map_load(m)) return 0;
        say("s3: map %u %ux%u %08lX %08lX %08lX\n", m, h.width, h.height, (unsigned long)crc32((uint8_t *)plane[0], PLANESIZE),
            (unsigned long)crc32((uint8_t *)plane[1], PLANESIZE), (unsigned long)crc32((uint8_t *)plane[2], PLANESIZE));
    }
    say("s3: time all %u maps loaded and CRCd (and printed) %lu ms\n", NUMMAPS, tm_ms() - t0);
    return map_time(0, 20) && map_time(big, 20);
}

/* ---- Graphics --------------------------------------------------------------------------------------------------- */

static uint8_t grhead[(NUMCHUNKS + 1u) * 3u];

static long grpos(unsigned c)
{
    unsigned long v = grhead[3 * c] | (unsigned long)grhead[3 * c + 1] << 8 | (unsigned long)grhead[3 * c + 2] << 16;
    return v == 0xFFFFFFUL ? -1L : (long)v;
}

static int graphics(void)
{
    unsigned fh, gfh, c, next, comp, expanded, made, r, big = 0, bigsize = 0, bigcomp = 0;
    unsigned long gsize, t0, ms;
    void *cbuf, *xbuf;
    uint8_t *src;
    long pos;

    if (!open_file("VGADICT.WL6", &fh)) return 0;
    if ((dict = malloc(255u * sizeof *dict)) == 0) return fail("no memory for the dictionary", 0);
    if (!readat(fh, 0, dict, 255u * sizeof *dict)) return 0;
    fs_close(fh);
    if (!open_file("VGAHEAD.WL6", &fh) || !readat(fh, 0, grhead, sizeof grhead)) return 0;
    fs_close(fh);
    if (!open_file("VGAGRAPH.WL6", &gfh)) return 0;
    gsize = file_size(gfh);
    if (mem_alloc(BIGBUF / 256u, 0, 0, &cbuf) || mem_alloc(BIGBUF / 256u, 0, 0, &xbuf))
        return fail("no memory for the graphics", 0);

    t0 = tm_ms();
    for (c = 0; c < NUMCHUNKS; ++c) {
        if ((pos = grpos(c)) < 0) continue;
        for (next = c + 1; next < NUMCHUNKS && grpos(next) < 0; ++next) ;
        if (grpos(next) < pos || (unsigned long)grpos(next) > gsize || grpos(next) - pos > (long)BIGBUF)
            return fail("a chunk's offsets", c);
        comp = (unsigned)(grpos(next) - pos);
        if (!readat(gfh, (unsigned long)pos, cbuf, comp)) return 0;
        src = cbuf;
        if (c >= STARTTILE8 && c < STARTEXTERN)
            expanded = 64u * NUMTILE8;          /* implicit, and the chunk holds fewer (the README) */
        else {
            if (comp < 4u || *(uint32_t *)src > BIGBUF) return fail("a chunk's length", c);
            expanded = (unsigned)*(uint32_t *)src;
            src += 4;
            comp -= 4;
        }
        made = huff(src, comp, xbuf, expanded);
        if (made == 0xFFFFu || (made != expanded && !(c >= STARTTILE8 && c < STARTEXTERN)))
            return fail("a chunk that doesn't expand", c);
        if (made > bigsize) { bigsize = made; bigcomp = comp; big = c; }
        say("s3: chunk %u %u %08lX\n", c, made, (unsigned long)crc32(xbuf, made));
    }
    say("s3: time all chunks read, expanded and CRCd (and printed) %lu ms\n", tm_ms() - t0);

    /* The measure: the largest picture's read (with its length) and its expansion, each 5 times */
    pos = grpos(big);
    t0 = tm_ms();
    for (r = 0; r < 5u; ++r)
        if (!readat(gfh, (unsigned long)pos, cbuf, bigcomp + 4u)) return 0;
    ms = tm_ms() - t0;
    t0 = tm_ms();
    for (r = 0; r < 5u; ++r)
        if (huff((uint8_t *)cbuf + 4, bigcomp, xbuf, bigsize) != bigsize) return fail("the largest chunk", big);
    t0 = tm_ms() - t0;
    say("s3: time chunk %u (%u bytes from %u): read %lu cycles; Huffman %lu cycles, %lu a byte (5 runs)\n",
        big, bigsize, bigcomp + 4u, cycles(ms, 5), cycles(t0, 5), cycles(t0, 5) / bigsize);
    fs_close(gfh);
    return 1;
}

int main(void)
{
    unsigned i, j;
    for (i = 0; i < 256u; ++i) {
        uint32_t c = i;
        for (j = 0; j < 8u; ++j) c = (c & 1u) ? 0xEDB88320UL ^ (c >> 1) : c >> 1;
        crctab[i] = c;
    }
    if (!vswap() || !maps() || !graphics()) return 1;
    fs_close(vfh);
    fs_close(mfh);
    say("s3: done\n");
    return 0;
}
