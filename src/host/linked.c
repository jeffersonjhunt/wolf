/*
 * linked.c: what id linked into the program as data, GAMEPAL.OBJ (the palette) and SIGNON.OBJ (the sign-on
 * screen). id declares each as one far byte and takes its address (ID_VH.H, ID_HEADS.H), so they are defined
 * here, apart from id's headers, at their full sizes. Nothing is drawn in W1, so both are zero; InitRedShifts
 * reads the palette, for the drawing only.
 */
unsigned char gamepal[768];
char signon[64000];
