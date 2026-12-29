/*
 * id_pm.c: ID_PM's page manager, on the host and the card, over the VSWAP file (docs/host.md, section 2;
 * plan section 2 on #11): each page is read on demand and kept, never purged; there is no EMS or XMS.
 *
 * A page is a 4 KB slot, and the slots are cut from blocks of 15 the platform gives (OO2_AllocBank: on the card
 * OODOS's mem_alloc, 241 pages from a bank's start; on the host the heap), OO2_PAGEPAD bytes into the block, so no
 * page crosses a bank, none ends at a bank's end, where a C pointer one past it would wrap to the bank's start, and
 * no sprite's column, which starts up to 63 bytes before its page, leaves the bank (W6, #15: oo2port.h). The card holds a few dozen
 * of OODOS's memory runs for every page, not one a page. The host cuts its memory the same way.
 */
#include "WL_DEF.H"

boolean			XMSPresent,EMSPresent;
word			XMSPagesAvail,EMSPagesAvail;
word			ChunksInFile,PMSpriteStart,PMSoundStart;
PageListStruct	far *PMPages;
char			PageFileName[13] = {"VSWAP."};

static int16_t	pagefile = -1;
static memptr	*pages;
static uint32_t	framecount;

#define SLOTS	OO2_BANKSLOTS	/* 4 KB slots a bank: the 16th would end at the bank's end (oo2port.h) */
static byte		*bank;			/* the bank slots are being cut from */
uint16_t		oo2_pagebanks;	/* the banks taken (oo2port.h) */
static uint16_t	slotsleft;

/* A zeroed slot for a page */
static memptr newslot (void)
{
	byte *slot;

	if (!slotsleft)
	{
		bank = OO2_AllocBank ();
		if (!bank)
			Quit ("PM_GetPage: out of memory");
		oo2_pagebanks++;
		slotsleft = SLOTS;
	}
	slot = bank + OO2_PAGEPAD + (SLOTS - slotsleft) * (uint16_t)PMPageSize;
	slotsleft--;
	memset (slot,0,PMPageSize);
	return slot;
}

void PM_Startup (void)
{
	word i;
	uint32_t *offsets;
	word *lengths;

	pagefile = open (PageFileName,O_RDONLY | O_BINARY);
	if (pagefile == -1)
		Quit ("PML_OpenPageFile: Unable to open page file");
	if (read (pagefile,&ChunksInFile,2) != 2 || read (pagefile,&PMSpriteStart,2) != 2
	|| read (pagefile,&PMSoundStart,2) != 2)
		Quit ("PML_OpenPageFile: header read failed");
	PMPages = calloc (ChunksInFile,sizeof(PageListStruct));
	pages = calloc (ChunksInFile,sizeof(memptr));
	offsets = malloc (4 * ChunksInFile);
	lengths = malloc (2 * ChunksInFile);
	if (!PMPages || !pages || !offsets || !lengths)
		Quit ("PM_Startup: out of memory");
	if (!CA_FarRead (pagefile,(byte far *)offsets,4 * (int32_t)ChunksInFile))
		Quit ("PML_OpenPageFile: Offset read failed");
	if (!CA_FarRead (pagefile,(byte far *)lengths,2 * (int32_t)ChunksInFile))
		Quit ("PML_OpenPageFile: Length read failed");
	for (i = 0; i < ChunksInFile; i++)
	{
		PMPages[i].offset = offsets[i];
		PMPages[i].length = lengths[i];
		PMPages[i].xmsPage = PMPages[i].emsPage = PMPages[i].mainPage = -1;
	}
	free (offsets);
	free (lengths);
}

void PM_Shutdown (void)
{
	if (pagefile != -1)
		close (pagefile);
	pagefile = -1;
}

void PM_Reset (void)
{
}

memptr PM_GetPageAddress (int16_t pagenum)
{
	if (pagenum < 0 || (word)pagenum >= ChunksInFile)
		return NULL;
	return pages[pagenum];
}

memptr PM_GetPage (int16_t pagenum)
{
	if (pagenum < 0 || (word)pagenum >= ChunksInFile)
		Quit ("PM_GetPage: Invalid page request");
	if (!pages[pagenum])
	{
		PageListStruct *page = &PMPages[pagenum];

		if (!page->offset)	// JDC: sparse page
			Quit ("Tried to load a sparse page!");
		if (page->length > PMPageSize)
			Quit ("PM_GetPage: a page longer than a slot");
		pages[pagenum] = newslot ();
		if (lseek (pagefile,page->offset,SEEK_SET) != (off_t)page->offset
		|| !CA_FarRead (pagefile,pages[pagenum],page->length))
			Quit ("PM_GetPage: can't read the page");
		page->mainPage = pagenum;
	}
	PMPages[pagenum].lastHit = framecount;
	return pages[pagenum];
}

void PM_Preload (boolean (*update)(word current,word total))
{
	if (update)
		update (1,1);
}

void PM_NextFrame (void)
{
	framecount++;
}

void PM_SetPageLock (int16_t pagenum, PMLockType lock)
{
	if (pagenum >= 0 && (word)pagenum < ChunksInFile)
		PMPages[pagenum].locked = lock;
}

void PM_SetMainPurge (int16_t level)
{
	(void)level;
}

void PM_SetMainMemPurge (int16_t level)
{
	(void)level;
}

void PM_CheckMainMem (void)
{
}
