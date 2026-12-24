/*
 * linked.c: what id linked into the program as data, GAMEPAL.OBJ (the palette) and SIGNON.OBJ (the sign-on
 * screen), on the card, as src/host/linked.c on the host. Nothing is drawn until W5 (src/port/video.c), so the
 * palette is zero, as the host's, and the sign-on screen, which nothing reads, is one byte: its 64,000 would not fit
 * the card's data bank. W5 brings both from the data (neither is in the .WL6 files) through OOGS.
 */
unsigned char gamepal[768];
char signon[1];
