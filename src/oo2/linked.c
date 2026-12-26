/*
 * linked.c: what id linked into the program as data, SIGNON.OBJ (the sign-on screen), on the card, as
 * src/host/linked.c on the host. Nothing reads it until W5's second pull request draws it from a file of the bundle
 * (its 64,000 bytes would not fit the card's data bank), so it is one byte. GAMEPAL.OBJ, the palette, is made into C
 * at build time from id's object by tools/omfdata.py (build/host/gen/gamepal.c: W5, #14), for both builds.
 */
char signon[1];
