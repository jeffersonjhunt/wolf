/*
 * id_mm.c: ID_MM's memory manager over a plain heap (docs/host.md, section 2). id's MM_GetPtr hands out
 * blocks, each with its owner (the pointer it was given through), a purge level and a lock; when memory runs out
 * it purges purgeable blocks, setting their owners to NULL, and compacts the rest. The game's logic never reads the
 * allocator, so here nothing is ever purged or moved (MM_SortMem does nothing); the purge levels and locks are
 * kept only to be checked. As id's, MM_FreePtr sets the owner to NULL, and Quits on a block it doesn't know.
 * Blocks are zeroed, so no run depends on what memory held before.
 *
 * On the card the heap is oocc's malloc, which takes its memory from OODOS (mem_alloc) and keeps every block within
 * one bank, as a C object must be: a block is at most 65,529 bytes. The host keeps the same limit, so a request the
 * card would refuse fails on both. id's largest is the 64,000-byte title picture; no block crosses a bank, so none
 * of id's walks over a block does either (the owner's decision 1 on #11).
 */
#include "WL_DEF.H"
#ifndef __OOCC__
#pragma pack()			/* the manager's own list is not one of id's structs: no packing (oocc packs all) */
#endif

mminfotype	mminfo;
memptr		bufferseg;
boolean		mmerror;
void		(* beforesort) (void);
void		(* aftersort) (void);

typedef struct mmblock
{
	memptr			*owner;
	uint32_t		size;			/* what MM_GetPtr was asked for (OO2_BlockSize) */
	int16_t			purge;
	boolean			locked;
	struct mmblock	*next;
} mmblock;

/* oocc's malloc's largest block, within one bank (its doc/oodos.md, "The heap") */
#define OO2_BLOCKMAX	65529ul

static mmblock	*blocks;
static boolean	bombonerror = true;

static mmblock *find (memptr *owner)
{
	mmblock *b;

	for (b = blocks; b; b = b->next)
		if (b->owner == owner)
			return b;
	return NULL;
}

void MM_Startup (void)
{
	/* What id's MM_Startup measured, as a machine with id's 640 KB would give it: InitGame wants 235,000 bytes */
	mminfo.nearheap = 0x4000;
	mminfo.farheap = 0x60000;
	mminfo.EMSmem = 0;
	mminfo.XMSmem = 0;
	mminfo.mainmem = mminfo.nearheap + mminfo.farheap;
	MM_GetPtr (&bufferseg,BUFFERSIZE);
}

void MM_Shutdown (void)
{
}

void MM_MapEMS (void)
{
}

void MM_GetPtr (memptr *baseptr,uint32_t size)
{
	mmblock *b;

	if (size > OO2_BLOCKMAX)
	{
		static char msg[60];

		sprintf (msg, "MM_GetPtr: %lu bytes is more than a bank", (unsigned long)size);
		Quit (msg);
	}
	b = calloc (1,sizeof *b);
	*baseptr = calloc (1,size ? (size_t)size : 1);
	if (!b || !*baseptr)
	{
		if (bombonerror)
			Quit ("MM_GetPtr: Out of memory!");
		mmerror = true;
		free (b);
		return;
	}
	b->owner = baseptr;
	b->size = size;
	b->next = blocks;
	blocks = b;
}

void MM_FreePtr (memptr *baseptr)
{
	mmblock **p, *b;

	for (p = &blocks; (b = *p) != NULL; p = &b->next)
		if (b->owner == baseptr)
			break;
	if (!b)
		Quit ("MM_FreePtr: Block not found!");
	*p = b->next;
	free (*baseptr);
	*baseptr = NULL;
	free (b);
}

/* The size a block was asked for, by its owner: the data sums' (src/port/sums.c), which read id's chunks as id's
   calls leave them */
uint32_t OO2_BlockSize (memptr *baseptr)
{
	mmblock *b = find (baseptr);

	if (!b)
		Quit ("OO2_BlockSize: Block not found!");
	return b->size;
}

void MM_SetPurge (memptr *baseptr, int16_t purge)
{
	mmblock *b = find (baseptr);

	if (!b)
		Quit ("MM_SetPurge: Block not found!");
	b->purge = purge;
}

void MM_SetLock (memptr *baseptr, boolean locked)
{
	mmblock *b = find (baseptr);

	if (!b)
		Quit ("MM_SetLock: Block not found!");
	b->locked = locked;
}

void MM_SortMem (void)
{
	if (beforesort)
		beforesort ();
	if (aftersort)
		aftersort ();
}

void MM_ShowMemory (void)
{
}

int32_t MM_UnusedMemory (void)
{
	return mminfo.mainmem / 2;
}

int32_t MM_TotalFree (void)
{
	return mminfo.mainmem / 2;
}

void MM_BombOnError (boolean bomb)
{
	bombonerror = bomb;
}

/* id gives the manager the signon screen's memory back: here that is SIGNON.BIN's block (src/port/id_vl.c) */
void MML_UseSpace (uint16_t segstart, uint16_t seglength)
{
	(void)segstart, (void)seglength;
	OO2_SignonFree ();
}
