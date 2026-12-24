/*
 * id_pm.c: ID_PM's page manager for the host, over the VSWAP file (docs/w1-host-plan.md, section 2): each page is
 * read on demand and kept. The card's is W2's, over OODOS's memory. There is no EMS or XMS.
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
		pages[pagenum] = calloc (1,PMPageSize > page->length ? PMPageSize : page->length);
		if (!pages[pagenum] || lseek (pagefile,page->offset,SEEK_SET) != (off_t)page->offset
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
