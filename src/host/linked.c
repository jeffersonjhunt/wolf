/*
 * linked.c: what id linked into the program as data, SIGNON.OBJ (the sign-on screen), on the host. id declares it as
 * one far byte and takes its address (ID_HEADS.H), so it is defined here, apart from id's headers, at its full
 * size: zero until W5's second pull request draws it. GAMEPAL.OBJ, the palette, is made into C at build time from
 * id's object by tools/omfdata.py (build/host/gen/gamepal.c: W5, #14), for both builds.
 */
char signon[64000];
