# One Off Wolfenstein's build, card, run and test, by the OO-2 SDK. After oocs's examples/starter and gs-hello, and
# DOOM's build.
#
#   make OO2SDK=...   (or export OO2SDK once; docs/BUILD.md). The SDK's version must be the one README.md pins.
#   make            build/WOLF3D.816, its map and its labels: id's code, the port's and the card's (src/oo2/), each
#                   file's code in a code bank of its own (tools/oo2link.py), linked with the SDK's OOGS (oogs.lib)
#   make data       fetch the game data from where WOLF_DATA_URI says into private/, and check each file's size and
#                   MD5 against tools/data.md5; fetches nothing if private/ already matches
#   make card       build/wolf.img: the SDK's OODOS card, with WOLF.OOF mounted as WOLF: at boot and made the current
#                   folder; on it WOLF3D.APP, the bundle (COMMAND.816, INFO, WOLFTAB.BIN, SIGNON.BIN and the data
#                   files)
#   make run        boot that card in the emulator: type WOLF3D at the prompt (Ctrl-] then q to quit)
#   make test       the card's tests, headless: test/wolf.test, id's start-up on the card, its ready line and data
#                   sums compared with the host build's (tools/cardcheck.py, tools/sumcheck.py); then test/crc.test,
#                   the CRC's 65816 assembly against its C reference on the card (-oocrctest); then
#                   test/cast.test, the ray cast's 65816 assembly against its C reference (-oocasttest N: 64 random
#                   views, the push wall's 8 and 2 of doors); then the
#                   screens' tests, test/screens.test (id's attract loop's first screens), test/menu.test (the main menu) and
#                   test/help.test (the help's first page), their CRCs and pictures compared with the host build's
#                   (tools/screencheck.py); then test/level.test, the level mode's state on E1M1 at load and a tic
#                   later, compared with the host build's (tools/levelcheck.py); at a milestone, -oolevel all in the
#                   test for every map too; then test/demos.test, demo 0: its golden lines, frames and palettes
#                   compared with the host build's (tools/democheck.py)
#   make demoview VIEW="N [S ...]"  by hand, outside the gate: demo 0 at view size N from frame S, card against
#                   host (no goldens but at 15), and the card's speed line (docs/BUILD.md)
#   make goldens    the golden reference (reference/README.md): id's code as imported, built for DOS in a container,
#                   plays id's four demos in DOSBox-X; its checksums and tables go to build/goldens/ and are checked
#                   against reference/goldens.sha256
#   make host       build/host/wolf3d: id's code with the port's changes, built on this machine with oocc's widths,
#                   with the screen in memory and the rest headless (docs/host.md, docs/BUILD.md)
#   make timing     the reference again, built with its timing log (reference/oo2ref_timing.c), into build/timing/:
#                   its checksums must be the goldens', and tools/ref/timing.py says whether the chaingun's sound
#                   ends where a model in game tics puts it (docs/host.md, section 3).
#   make golddump   the reference again with OO2REF_GOLDEN_DUMP, into build/golddump/: GOLDEN.BIN, the bytes of each
#                   step's state, for make hosttest's report of what differs.
#   make refshots   the reference again with OO2REF_SHOTS, into build/refshots/: id's own VGA code draws the screens
#                   each screens' test reaches, each kept as DOSBox-X's VGA shows it, checked against
#                   reference/shots.sha256, for make hosttest.
#   make refframes  the reference again with OO2REF_FRAMES, into build/refframes/: id's own renderer draws every frame
#                   of demo 0, each frame's view kept as its CRC-32 (the first whole), checked against
#                   reference/frames.sha256, for make hosttest.
#                   These four, and make timing, run tools/ref/goldens.sh, which takes a run's outputs from the
#                   reference cache (~/.cache/wolf-ref) when the run's key, the whole of its inputs, is unchanged, and
#                   says "refcache: OUT cached KEY" or "ran KEY". Their checks against the SHA-256s run either way.
#                   REFCACHE=off makes the runs again and replaces their entries (reference/README.md, "The cache")
#   make refcache-clean  empties the reference cache (make clean leaves it)
#   make atanref    the reference's own atan2 at the directions nearest id's aiming thresholds, against the port's
#                   integer one (tools/mkatan.py, src/port/atan2.c).
#   make hostunit   the host build's unit tests, each against its reference, and demo 0's step 0 against the golden,
#                   by the demo and by the level mode on its map (-oolevel 3 7)
#   make hosttest   hostunit, then the four demos on the host compared with the reference step by step, and the
#                   screens' tests' screens with the reference's in every pixel. Needs make goldens, make golddump
#                   and make refshots first: the host's tests never run the reference themselves
#   make audit16    the 16-bit audit of id's files as the host compiles them, against its reviewed list (Docker;
#                   docs/audit16.md)
#
# The gate is sh tools/rungate.sh: make clean, then the targets it is given by name, or all of the gate's with none
# (CLAUDE.md, "What verify means here"). Its record is a run on the fleet's Actions runner, in the image
# tools/builder/Dockerfile describes: that image is the reference's machine and holds the audit's compiler, id's
# code as imported and the game data, so there the reference's runs and the audit are made in place, with no Docker
# (WOLF_REF_USER, WOLF_REF_GIT, WOLF_AUDIT_HERE and WOLF_DATA_DIR, which the image sets; docs/BUILD.md, "On the
# runner"). A job shares its build host with one other (gate scaffold 4): a run that times something by the host's
# clock asks for a quiet host (forge.py gate start ... --quiet-host, or /gate/gate-quiet around the timed step). The
# card's times and make timing's log are the emulators' own clocks and need none (CLAUDE.md, "How work is run").
#   make oocheck    id's files and the port's compiled with oocc, as the card compiles them: no error, and no warning
#                   of lost bits that tools/oocheck/reviewed.txt doesn't account for (tools/oocheck.py)
#   make enumcheck  oocc and the host compiler agree on the size and signedness of each of id's enum types
#                   (tools/enumcheck.py)
#   make clean      removes build/ (the reference cache stays: make refcache-clean)
#
# The card carries the game data: it is for testing only, never published or released (CLAUDE.md).

# The SDK's tools are prerequisites too, but a different SDK's may be older than what they built: after switching
# SDKs, run make clean. Taken before the line below, so that clean and data, which need no SDK, still run without one.
SDKDEP := $(if $(OO2SDK),$(OO2SDK)/bin/cl65 $(OO2SDK)/bin/oo2-mkcard)
OO2SDK ?= $(error set OO2SDK to the SDK's folder, the one holding bin/ and README.txt; docs/BUILD.md)

# The SDK this port builds with, from the first line of README.md that says "OO-2 SDK x.y.z": its version, its
# card's OODOS ("OODOS x.y's card") and its kit ("kit name/x.y").
SDKPIN  := $(shell grep -m 1 'OO-2 SDK [0-9]' README.md | sed -n 's/.*OO-2 SDK \([0-9][0-9.]*[0-9]\).*/\1/p')
CARDPIN := $(shell grep -m 1 'OO-2 SDK [0-9]' README.md | sed -n 's/.*OODOS \([0-9][0-9.]*[0-9]\).s card.*/\1/p')
KITPIN  := $(shell grep -m 1 'OO-2 SDK [0-9]' README.md | sed -n 's/.*kit \([a-z0-9]*\/[0-9][0-9.]*[0-9]\).*/\1/p')

NAME   := WOLF3D
B      := build
DATA   := private
# The gate's builder image holds the game data (WOLF_DATA_DIR, tools/builder/Dockerfile): a checkout with no
# private/, as a job's is, gets a link to it. Nowhere else is the variable set. An image built without the data
# has no such folder, no link is made, and whatever needs the data fails as it does anywhere.
ifneq ($(WOLF_DATA_DIR),)
ifeq ($(wildcard $(DATA)),)
ifneq ($(wildcard $(WOLF_DATA_DIR)/.),)
$(shell ln -s $(WOLF_DATA_DIR) $(DATA))
endif
endif
endif
# id's code as imported is the git tree reference/REF names. A clone of one commit (a job's) does not hold it: the
# builder image does, in the git folder WOLF_REF_GIT names (tools/ref/goldens.sh reads the same variable).
REFGIT := git $(if $(WOLF_REF_GIT),--git-dir=$(WOLF_REF_GIT))
# make REFCACHE=off: the reference's runs are made again, not taken from the cache (tools/ref/goldens.sh)
export REFCACHE

# id's files both builds compile (the others, ID_MM, ID_PM, ID_VL, ID_IN, ID_SD and the .ASM files, are the
# machine's, replaced: below; ID_VH is id's from W5, #14, with its inline assembly in C), and the host build's folder
HOSTID := WL_MAIN WL_TEXT WL_MENU WL_INTER WL_GAME WL_PLAY WL_DEBUG WL_DRAW WL_SCALE WL_STATE WL_AGENT WL_ACT1 \
          WL_ACT2 ID_CA ID_US_1 ID_VH
HB     := $(B)/host

# The data files (tools/data.md5): CONFIG.WL6 is id's settings, kept outside the bundle (spec.md, "Saves and
# settings"); the others are what the host build reads. The card's bundle has the same files, except that in place
# of VGAGRAPH, VGAHEAD and VGADICT it has the pictures expanded at build time (VGAXGRAPH, below).
WL6     := $(shell sed -n 's/^[0-9a-f]\{32\} *[0-9]* *\([A-Z0-9]*\.WL6\)$$/\1/p' tools/data.md5)
CONFIG  := $(DATA)/CONFIG.WL6
APPDATA := $(filter-out $(CONFIG),$(addprefix $(DATA)/,$(WL6)))
VGADATA := $(addprefix $(DATA)/,VGAGRAPH.WL6 VGAHEAD.WL6 VGADICT.WL6)
VGAXGRAPH := $(B)/VGAXHEAD.WL6 $(B)/VGAXGRPH.WL6
CARDDATA := $(filter-out $(VGADATA),$(APPDATA)) $(VGAXGRAPH)

all: $(B)/$(NAME).816

# A step that fails leaves nothing behind for the next make to take as done.
.DELETE_ON_ERROR:

# The card's clock: mkfs.oofs and oofs stamp the volume and its files with SOURCE_DATE_EPOCH when it is set, and with
# the time of the build when it isn't (oo2-mkcard's FAT stamps are fixed already), so without it two cards from one
# tree differ (the test audit, #66). The gate's workflow sets the same value, the fleet's fixed test time (2026-12-04
# 12:00:00 UTC), so a card made here is the gate's, byte for byte.
export SOURCE_DATE_EPOCH ?= 1796385600

# The SDK is the one README.md pins: its share/oo2/sdk.conf says its version, its kit and its card
# (share/oo2/card/oodos2-x.y.img).
SDKCONF := $(OO2SDK)/share/oo2/sdk.conf
sdk:
	@v=$$(sed -n 's/^VERSION=//p' $(SDKCONF) 2>/dev/null); \
	k=$$(sed -n 's/^KIT=//p' $(SDKCONF) 2>/dev/null); \
	c=$$(sed -n 's/^CARD=.*oodos2-\([0-9.]*[0-9]\)\.img$$/\1/p' $(SDKCONF) 2>/dev/null); \
	test -n "$(SDKPIN)" -a -n "$(CARDPIN)" -a -n "$(KITPIN)" || \
		{ echo "sdk: README.md pins no 'OO-2 SDK x.y.z (OODOS x.y's card, ..., kit name/x.y)'"; exit 1; }; \
	test "$$v" = "$(SDKPIN)" || { echo "sdk: OO2SDK is version '$$v', README.md pins $(SDKPIN) (docs/BUILD.md)"; exit 1; }; \
	test "$$k" = "$(KITPIN)" || { echo "sdk: OO2SDK's kit is '$$k', README.md pins $(KITPIN) (docs/BUILD.md)"; exit 1; }; \
	test "$$c" = "$(CARDPIN)" || { echo "sdk: OO2SDK's card is OODOS '$$c', README.md pins $(CARDPIN) (docs/BUILD.md)"; exit 1; }

# The game data: fetched only by "make data", never by a build. A build without it fails and says what to do.
data:
	python3 -I tools/wl6data.py fetch $(DATA)

$(DATA)/%.WL6:
	@echo "no $@: run make data, or put your own copy there (docs/BUILD.md, 'The game data')"; exit 1

# The card's program (W2, #11): id's files (HOSTID, below) as they are in wolf3d/, the port's shared files
# (src/port/: the replacements for id's assembly and Borland's library, the screen's seam (id_vl.c), the headless
# devices, the memory and page managers, the tables' reader) and the card's own (src/oo2/: the start, the files,
# printing to COM1, the screen on OOGS). Each is
# compiled to assembly by oocc after borland.h, by a two-line wrapper, as make oocheck compiles it (oocc has no
# -include): id's without --warnings-as-errors (the owner's decision 6 on #11; make oocheck decides which warnings
# fail), the port's and the card's with it. Then tools/oo2link.py (DOOM's) packs the files' code into code banks,
# largest first, and links with the SDK's OOGS (oogs.lib, named after the sources, as os.lib is): -m writes the map,
# -Ln the labels (the debugger's --symbols). The stack is STACK bytes in bank 0's shared pool (oocc's doc/oodos.md:
# measure, then ask for that with room); the program prints its deepest use at its end. W3 (#12) measured 1,040
# bytes below main at the deepest, in id's start-up, on start-up and one quiet tic of E1M1 only. W4 (#13) measured
# it over the four demos' play, 5,390 steps: 1,040 bytes again, so start-up is still the deepest. The program paints
# STACK less 576 bytes (512 kept for what is above main, 64 for its own frame) and flags an overflow only once the
# lowest painted byte is gone. By the owner's decision 6 on #13 STACK is the deepest, plus those 576, plus at least
# 1 KB of room, rounded up to 512: 1,040 + 576 + 1,024 = 2,640, so 3,072. On SDK 0.7.0 (#53) the deepest is 1,176
# bytes, in test/screens.test's run (1,144 in the menu's, the help's and the demos'): 1,176 + 576 + 1,024 = 2,776,
# so 3,072 stands. That paints 2,496 bytes, about 1,320 more than the deepest use before an overflow is flagged.
STACK    := 3072
# W4 (#13): the card's build has the golden checksums (id's OO2_GOLDEN blocks, and reference/oo2ref_golden.c built
# with OO2_GOLDBUF: the owner's decisions 1 and 7 on #13); they run only with -oodemos (src/oo2/demos.c).
OO2DEFS  := -DOO2_GOLDEN -DOO2_GOLDBUF
OO2B     := $(B)/oo2
OO2CC    := $(OO2SDK)/bin/cc65 -t oodos -O $(OO2DEFS) -DOO2_STACKSIZE=$(STACK)UL -I src/port -I src/oo2 -I $(OO2SDK)/include \
            -I $(B)/oo/src -I $(B)/oo/shim
OO2HDRS  := $(wildcard wolf3d/WOLFSRC/*.H src/port/*.h) $(B)/oo/shim/.done $(B)/oo/src/.done Makefile $(SDKDEP)
OO2IDS   := $(addprefix $(OO2B)/,$(addsuffix .s,$(HOSTID)))
OO2GEN   := $(OO2B)/rndtable.s $(OO2B)/oo2ref_states.s $(OO2B)/oo2ref_golden.s $(OO2B)/gamepal.s
OO2PORTS := $(addprefix $(OO2B)/,$(notdir $(patsubst %.c,%.s,$(wildcard src/port/*.c)))) $(OO2GEN)
OO2OWNS  := $(addprefix $(OO2B)/,$(notdir $(patsubst %.c,%.s,$(wildcard src/oo2/*.c))))
# The card's own 65816 assembly (W4, #13), linked as it is: OO2_CrcOf (src/oo2/crc816.s), whose C reference is
# src/port/crc.c's, OO2_CrcOfC on the card; -oocrctest compares the two (src/oo2/crctest.c, test/crc.test). Each is
# named apart from the C files, as oo2link.py works on each file by its name.
OO2OWNASM := $(wildcard src/oo2/*.s)
OO2ASM   := $(OO2IDS) $(OO2PORTS) $(OO2OWNS) $(OO2OWNASM)
# The card tests' string literals leave the data bank for their own code banks at the link (tools/oo2link.py's
# --fartext, W6, #15: the owner's decisions on the plan in comment 10200): 3,700 bytes on SDK 0.9.0, room for G5.
OO2FARTEXT := casttest drawtest crctest
oo2wrap   = mkdir -p $(OO2B) && printf '\043include "borland.h"\n\043include "%s"\n' $(notdir $<) > $(OO2B)/oo_$*.c

$(OO2IDS): $(OO2B)/%.s: wolf3d/WOLFSRC/%.C $(OO2HDRS) | sdk
	$(oo2wrap)
	$(OO2CC) -I $(B)/oo/src -o $@ $(OO2B)/oo_$*.c
$(filter-out $(OO2GEN),$(OO2PORTS)): $(OO2B)/%.s: src/port/%.c $(OO2HDRS) | sdk
	$(oo2wrap)
	$(OO2CC) --warnings-as-errors -I $(dir $<) -o $@ $(OO2B)/oo_$*.c
$(OO2B)/rndtable.s $(OO2B)/gamepal.s: $(OO2B)/%.s: $(HB)/gen/%.c $(OO2HDRS) | sdk
	$(oo2wrap)
	$(OO2CC) --warnings-as-errors -I $(dir $<) -o $@ $(OO2B)/oo_$*.c
# id's states by name (the goldens' numbering), which the level mode writes a state as (W3, #12)
$(OO2B)/oo2ref_states.s: $(OO2B)/%.s: $(HB)/oo2ref_states.c $(OO2HDRS) | sdk
	$(oo2wrap)
	$(OO2CC) --warnings-as-errors -I $(dir $<) -o $@ $(OO2B)/oo_$*.c
# the golden checksums, the reference's own code (W4, #13)
$(OO2B)/oo2ref_golden.s: $(OO2B)/%.s: reference/oo2ref_golden.c $(OO2HDRS) | sdk
	$(oo2wrap)
	$(OO2CC) --warnings-as-errors -I $(dir $<) -o $@ $(OO2B)/oo_$*.c
$(OO2OWNS): $(OO2B)/%.s: src/oo2/%.c $(OO2HDRS) | sdk
	$(oo2wrap)
	$(OO2CC) --warnings-as-errors -I $(dir $<) -o $@ $(OO2B)/oo_$*.c

$(B)/$(NAME).816: $(OO2ASM) tools/oo2link.py Makefile $(SDKDEP) | sdk $(B)
	python3 -I tools/oo2link.py --fartext "$(OO2FARTEXT)" $(OO2SDK) $@ $(STACK) $(OO2B)/link "oogs.lib os.lib" $(OO2ASM)

# WOLF.OOF: a read-only OOFS volume of its own (spike S3), as DOOM's GAMES.OOF. On it, WOLF3D.APP: an OODOS bundle (a
# folder flagged as one, run by its COMMAND.816) holding the program and the data (spec.md, "What it is"). The shell
# finds WOLF3D.APP in the current folder when WOLF3D is typed, so the card makes WOLF: current. Made from the data,
# so as private as it. The data is checked first: a wrong file stops the build.
# The bundle is an application's (the owner's decisions 4 and 5 on #11): the folder's type APPL and creator wolf (a
# private code, all lower case, until the owner's registration of WOLF reaches an SDK), and its INFO manifest
# (src/oo2/INFO: NAME, CREATOR and COMMAND). oofs bundle, which checks it, stays out of the build: its check (SDK
# 0.4.0's and 0.7.0's) wants COMMAND's name with .816 (WOLF3D.816), where OOFS's spec and OODOS run COMMAND.816;
# the owner files that on oofs. WOLFTAB.BIN, the tables, is beside the data, and the pictures are there expanded
# (CARDDATA).
$(B)/WOLF.OOF: $(B)/$(NAME).816 $(B)/WOLFTAB.BIN $(B)/SIGNON.BIN src/oo2/INFO $(CARDDATA) $(CONFIG) tools/data.md5 \
		tools/wl6data.py Makefile $(SDKDEP) | sdk $(B)
	python3 -I tools/wl6data.py check $(DATA)
	rm -f $@
	$(OO2SDK)/bin/mkfs.oofs -s 8M -L WOLF -q $@
	$(OO2SDK)/bin/oofs $@ mkdir :WOLF3D.APP
	$(OO2SDK)/bin/oofs $@ cp $(B)/$(NAME).816 :WOLF3D.APP/COMMAND.816
	$(OO2SDK)/bin/oofs $@ settype :WOLF3D.APP/COMMAND.816 X816
	$(OO2SDK)/bin/oofs $@ cp src/oo2/INFO :WOLF3D.APP/INFO
	$(OO2SDK)/bin/oofs $@ cp $(B)/WOLFTAB.BIN :WOLF3D.APP/WOLFTAB.BIN
	$(OO2SDK)/bin/oofs $@ cp $(B)/SIGNON.BIN :WOLF3D.APP/SIGNON.BIN
	for f in $(CARDDATA); do $(OO2SDK)/bin/oofs $@ cp $$f :WOLF3D.APP/$$(basename $$f) || exit 1; done
	$(OO2SDK)/bin/oofs $@ settype :WOLF3D.APP APPL wolf
	$(OO2SDK)/bin/oofs $@ flags :WOLF3D.APP +bundle

# VGAGRAPH's chunks expanded at build time (S3's decision on #11), which the card reads with no Huffman: id's two
# files with the Huffman taken out, and the pictures and tile8s in rows, not by plane (W5, #14: the owner's
# decision 5 on its plan) (tools/mkvgaexp.py). From the game data, checked first: build/ only.
$(VGAXGRAPH) &: tools/mkvgaexp.py wolf3d/WOLFSRC/GFXV_WL6.H $(VGADATA) tools/data.md5 | $(B)
	python3 -I tools/wl6data.py check $(DATA)
	python3 -I tools/mkvgaexp.py wolf3d/WOLFSRC/GFXV_WL6.H $(DATA) $(B)

# id's settings in SYSTEM:/Data/WOLF3D/, outside the bundle (spec.md, "Saves and settings")
$(B)/wolf.img: $(B)/WOLF.OOF $(CONFIG) Makefile $(SDKDEP) | sdk
	$(OO2SDK)/bin/oo2-mkcard --file WOLF.OOF=$(B)/WOLF.OOF --put Data/WOLF3D/CONFIG.WL6=$(CONFIG) \
		--run 'MOUNT WOLF: WOLF.OOF -RO' --run 'CD WOLF:' $@

card: $(B)/wolf.img

run: $(B)/wolf.img
	$(OO2SDK)/bin/oo2-run $(B)/wolf.img

# W2 (#11): the card runs id's start-up, prints its ready line, then reads all of the game's data through id's
# calls and prints a CRC of each piece (-oosums: src/port/sums.c); the host build does the same in a run folder of
# its own, from VGAGRAPH by id's Huffman where the card reads the pictures expanded. tools/cardcheck.py compares the
# two ready lines, and tools/sumcheck.py the two lists of sums, entry by entry. oo2-test's --timeout bounds each
# step in this computer's seconds: the card's read of everything is one step.
# W4 (#13, the owner's decision 3): the card compares OO2_CrcOf's 65816 assembly with its C reference
# (-oocrctest: src/oo2/crctest.c), in place of id's start-up, and test/crc.test waits for its pass line. About 13 s
# of this computer's, with the boot; 300 s is a bound with room for a slower or busier machine, not a measure.
# W6 (#15, the owner's decision 2 on its plan): the card compares the ray cast's 65816 assembly (src/oo2/cast816.s)
# with its C reference, src/port/raycast.c (-oocasttest N: src/oo2/casttest.c), once id's start-up is done, over N
# of S1's random views, 8 fixed views of the push wall and 2 of doors, and test/cast.test waits for its pass line.
# test/cast.test gives N 64 (the owner's decision 1 on the test audit, #66; 250 before): the whole test, its
# arithmetic and draw sections with it, 171 s of the card's time. At a milestone, by hand, with "-oocasttest 64"
# changed to "-oocasttest 1000", all 1,000 random views: about 24 minutes of the card's time, an estimate. CASTTIMEOUT is a bound with room for a slower or busier machine, not a measure.
CASTVIEWS   := $(shell sed -n 's/^usb WOLF3D -oocasttest \([0-9]*\)\\r$$/\1/p' test/cast.test)
CASTTIMEOUT := $(if $(filter 1000,$(CASTVIEWS)),3900,1200)
# W3 (#12): the card runs the level mode (-oolevel 0 0: src/port/level.c), E1M1 at load and a tic later, a CRC
# line for each piece of the level's state and each record; the host build does the same in a run folder of its
# own, and tools/levelcheck.py compares the two entry by entry (with the ready lines, by cardcheck). The card's
# whole run is one step of oo2-test's: about 16 s of the card's time and 13 s of this computer's, so 300 s is a
# bound with room for a slower or busier machine, not a measure. At a milestone, by hand (the owner's decision on
# #12): with test/level.test's "-oolevel 0 0" changed to "-oolevel all", make test runs every map at load too,
# on both builds: the host is given what the test types (LEVEL). That takes about 4 minutes of the card's time, so
# the bound is then 900 s.
LEVEL     := $(shell sed -n 's/^usb WOLF3D -oolevel \(.*\)\\r$$/\1/p' test/level.test)
LEVELTIMEOUT := $(if $(filter all,$(LEVEL)),900,300)
# W4 (#13): the card plays id's demos with the golden checksums (test/demos.test: -oodemos 1, demo 0 in full) and
# the host build the same demos in a run folder of its own; tools/democheck.py compares the card's lines with the
# host's GOLDEN.TXT, line by line, and with the goldens' first lines (make goldens' build/goldens/GOLDEN.TXT, which
# must be there: review D3 on #13), and with all four demos the card's lines with the goldens' hash too. Demo 0 (692
# lines) took W4's run about 345 s of the card's time and 164 s of this computer's; 600 s is a bound with room for a
# slower or busier machine, not a measure. At a milestone, by hand (the owner's decision 4 on #13), with "-oodemos 1"
# changed to "-oodemos 4", make test plays all four (5,394 lines): about 2,260 s of the card's time and 1,050 s
# here, so the bound is then 3,600 s, by the same rule (about three times). W6 (#15, the owner's decision 4 on its plan):
# the card draws each frame through G5 and prints its CRC, "wolf: frame D F S CRC", which democheck compares with the
# host's FRAMES.TXT, every frame; with -ooframeshot both keep demo 0's first frame as shot 0, compared in every pixel.
# Demo 0 then took about 475 s of the card's time, 190 s of this computer's and 238 s of the runner's (run 140): the
# bound is 900 s, nearly four times the runner's, and 5,400 s for all four (about seven times as long).
DEMOS     := $(shell sed -n 's/^usb WOLF3D -oodemos \([1-4]\) -ooframeshot\\r$$/\1/p' test/demos.test)
DEMOTIMEOUT := $(if $(filter 4,$(DEMOS)),5400,900)
# W5 (#14, the owner's decisions 9 to 11 on its plan): the screens' tests (SHOTRUNS). Each card runs id's attract
# loop, or its help screens, and prints each of the first screens it shows, and holds some on its screen for the
# test's pictures (-ooscreens N -ooshot I..., with -ookey I K or -oohelp: src/port/id_vl.c): test/screens.test the
# attract loop's first five, with the title and the play screen; test/menu.test the main menu, by a key at the
# title; test/help.test the help's first page. The host build does the same with what each test types, in a run
# folder of its own (build/host/<test>/), writing SHOTi.BIN for each shot. tools/screencheck.py compares the two
# lists of screens, then each picture with the host's shot in every pixel (each 640 x 480 PPM from oo2-test's
# screen step, build/shot-<test>I.ppm, made from the game data). Each card's whole run is one step of oo2-test's
# after the OOGS line; 600 s is a bound with room, not a measure.
SHOTRUNS  := screens menu help
testargs   = sed -n 's/^usb WOLF3D \(-oo.*\)\\r$$/\1/p' test/$(1).test
HOSTREADY := $(HB)/ready
HOSTLEVEL := $(HB)/level
HOSTDEMOS := $(HB)/demos
test: $(B)/wolf.img test/wolf.test test/crc.test test/cast.test $(addprefix test/,$(addsuffix .test,$(SHOTRUNS))) test/level.test \
		test/demos.test $(HB)/wolf3d $(B)/WOLFTAB.BIN $(B)/SIGNON.BIN \
		tools/cardcheck.py tools/sumcheck.py tools/screencheck.py tools/levelcheck.py tools/democheck.py tools/ref/golddiff.py
	test -n "$(LEVEL)" || { echo "test: test/level.test types no 'WOLF3D -oolevel ...'"; exit 1; }
	test -n "$(DEMOS)" || { echo "test: test/demos.test types no 'WOLF3D -oodemos N -ooframeshot' (N 1 to 4)"; exit 1; }
	test -n "$(CASTVIEWS)" || { echo "test: test/cast.test types no 'WOLF3D -oocasttest N' (1 to 1000)"; exit 1; }
	for r in $(SHOTRUNS); do $(call testargs,$$r) | grep -q -- '-ooscreens .*-ooshot [0-9]' || \
		{ echo "test: test/$$r.test types no 'WOLF3D ... -ooscreens N -ooshot I...'"; exit 1; }; done
	rm -f $(B)/test.log $(B)/crc.log $(B)/cast.log $(addprefix $(B)/,$(addsuffix .log,$(SHOTRUNS))) $(B)/level.log $(B)/demos.log \
		$(HOSTREADY)/ready.txt $(HOSTLEVEL)/level.txt $(HOSTDEMOS)/GOLDEN.TXT $(HOSTDEMOS)/GOLDEN.BIN $(B)/demos.txt \
		$(HOSTDEMOS)/FRAMES.TXT $(HOSTDEMOS)/PALETTE.TXT $(HOSTDEMOS)/SHOT0.BIN \
		$(addsuffix /SHOT*.BIN,$(addprefix $(HB)/,$(SHOTRUNS))) $(B)/shot*.ppm
	for d in $(HOSTREADY) $(HOSTLEVEL) $(HOSTDEMOS) $(addprefix $(HB)/,$(SHOTRUNS)); do mkdir -p $$d && \
		for f in $(APPDATA) $(B)/WOLFTAB.BIN $(B)/SIGNON.BIN; do ln -sf $(CURDIR)/$$f $$d/ || exit 1; done && \
		cp --remove-destination $(CONFIG) $$d/CONFIG.WL6 || exit 1; done
	cd $(HOSTREADY) && ../wolf3d -oosums > ready.txt
	cd $(HOSTLEVEL) && ../wolf3d -oolevel $(LEVEL) > level.txt
	cd $(HOSTDEMOS) && ../wolf3d -oodemos $(DEMOS) -ooframeshot > out.txt
	for r in $(SHOTRUNS); do a=$$($(call testargs,$$r)) && test -n "$$a" && (cd $(HB)/$$r && ../wolf3d $$a > screens.txt) || exit 1; done
	$(OO2SDK)/bin/oo2-test --timeout 600 --transcript $(B)/test.log $(B)/wolf.img test/wolf.test
	python3 -I tools/cardcheck.py $(HOSTREADY)/ready.txt $(B)/test.log
	python3 -I tools/sumcheck.py $(HOSTREADY)/ready.txt $(B)/test.log
	$(OO2SDK)/bin/oo2-test --timeout 300 --transcript $(B)/crc.log $(B)/wolf.img test/crc.test
	$(OO2SDK)/bin/oo2-test --timeout $(CASTTIMEOUT) --transcript $(B)/cast.log $(B)/wolf.img \
		test/cast.test
	for r in $(SHOTRUNS); do \
		$(OO2SDK)/bin/oo2-test --timeout 600 --transcript $(B)/$$r.log $(B)/wolf.img test/$$r.test && \
		python3 -I tools/cardcheck.py $(HOSTREADY)/ready.txt $(B)/$$r.log && \
		python3 -I tools/screencheck.py list wolf3d/WOLFSRC/GFXV_WL6.H test/$$r.test $(HB)/$$r/screens.txt $(B)/$$r.log && \
		for i in $$($(call testargs,$$r) | sed 's/.* -ooshot //'); do python3 -I tools/screencheck.py shot \
			"$$r screen $$i" $(HB)/$$r/SHOT$$i.BIN $(B)/shot-$$r$$i.ppm || exit 1; done || exit 1; done
	$(OO2SDK)/bin/oo2-test --timeout $(LEVELTIMEOUT) --transcript $(B)/level.log $(B)/wolf.img \
		test/level.test
	python3 -I tools/cardcheck.py $(HOSTLEVEL)/level.txt $(B)/level.log
	python3 -I tools/levelcheck.py $(HOSTLEVEL)/level.txt $(B)/level.log
	$(OO2SDK)/bin/oo2-test --timeout $(DEMOTIMEOUT) --transcript $(B)/demos.log $(B)/wolf.img \
		test/demos.test
	python3 -I tools/cardcheck.py $(HOSTREADY)/ready.txt $(B)/demos.log
	python3 -I tools/democheck.py $(HOSTDEMOS) $(B)/demos.log $(B)/demos.txt $(B)/goldens/GOLDEN.TXT \
		reference/goldens.sha256
	python3 -I tools/screencheck.py shot "demo 0 frame 0" $(HOSTDEMOS)/SHOT0.BIN $(B)/shot-frame0.ppm

# W6's fourth pull request (#15, the owner's decisions 6 on W6's plan and on its fourth pull request's): make demoview
# VIEW="N [S N S ...]" plays test/demos.test's demos at other view sizes, by hand, outside the gate: the card and the
# host with -ooview N S for each pair (S 0 if it is left out: from the demo's first frame; src/port/video.c), the
# host in build/host/demoview/. tools/democheck.py holds the card's golden lines, frames and palettes to the host's;
# the goldens only at VIEW=15, the demos' own size, since at any other the game isn't id's (and make goldens must
# have been run for that one). The card's speed line is the run's record (docs/BUILD.md). Its bound is the demos'.
VIEW      ?=
VIEWARGS   = $(shell echo '$(VIEW)' | awk '{for (i = 1; i <= NF; i += 2) printf " -ooview %s %s", $$i, (i < NF ? $$(i + 1) : 0)}')
HOSTVIEW  := $(HB)/demoview
demoview: $(B)/wolf.img test/demos.test $(HB)/wolf3d $(B)/WOLFTAB.BIN $(B)/SIGNON.BIN tools/democheck.py
	test -n "$(VIEW)" || { echo "demoview: give VIEW=\"N [S N S ...]\": view sizes 4 to 20, each from frame S"; exit 1; }
	test -n "$(DEMOS)" || { echo "demoview: test/demos.test types no 'WOLF3D -oodemos N -ooframeshot' (N 1 to 4)"; exit 1; }
	rm -rf $(HOSTVIEW) $(B)/demoview.log $(B)/demoview.test $(B)/demoview.txt $(B)/shot-demoview0.ppm
	mkdir -p $(HOSTVIEW) && for f in $(APPDATA) $(B)/WOLFTAB.BIN $(B)/SIGNON.BIN; do ln -sf $(CURDIR)/$$f $(HOSTVIEW)/ || exit 1; done && \
		cp --remove-destination $(CONFIG) $(HOSTVIEW)/CONFIG.WL6
	sed -e 's/^\(usb WOLF3D -oodemos [1-4] -ooframeshot\)\\r$$/\1$(VIEWARGS)\\r/' \
		-e 's|build/shot-frame0.ppm|build/shot-demoview0.ppm|' test/demos.test > $(B)/demoview.test
	grep -q -- '-ooview' $(B)/demoview.test || { echo "demoview: test/demos.test's WOLF3D line isn't as make test reads it"; exit 1; }
	cd $(HOSTVIEW) && ../wolf3d -oodemos $(DEMOS)$(VIEWARGS) > out.txt
	$(OO2SDK)/bin/oo2-test --timeout $(DEMOTIMEOUT) --transcript $(B)/demoview.log $(B)/wolf.img $(B)/demoview.test
	python3 -I tools/democheck.py $(HOSTVIEW) $(B)/demoview.log $(B)/demoview.txt \
		$(if $(filter-out 15 0,$(VIEW)),-,$(B)/goldens/GOLDEN.TXT)
	grep -a 'wolf: speed ' $(B)/demoview.log | sed 's/^[^w]*//'

# The golden reference: built from wolf3d/ as imported (the git tree reference/REF names), never from the working
# tree, so later changes to id's code can't move the goldens. From the game data, checked first: build/ only.
GOLDENS := $(B)/goldens
# What the reference's runs are made from: reference/ less its documents and its committed hashes
REFSRC  := $(filter-out reference/README.md reference/goldens.sha256 reference/shots.sha256 reference/frames.sha256,\
             $(wildcard reference/*))

goldens: $(GOLDENS)/GOLDEN.TXT
	cd $(GOLDENS) && sha256sum -c $(CURDIR)/reference/goldens.sha256
	python3 -I tools/ref/tables.py check $(GOLDENS)/TABLES.BIN

$(GOLDENS)/GOLDEN.TXT: $(REFSRC) tools/ref/goldens.sh tools/ref/inside.sh tools/ref/refkey.sh tools/data.md5 $(APPDATA) $(CONFIG) | $(B)
	python3 -I tools/wl6data.py check $(DATA)
	tools/ref/goldens.sh $$(cat reference/REF) $(GOLDENS)

# The host build (docs/host.md): id's files, rewritten at build time to oocc's widths (tools/host16.py,
# checked by its own test as it runs), with oocc's plain char and enums, and the port's replacements for id's
# assembly and Borland's library, the screen's seam and the headless devices, shared with the card (src/port/), and
# the host's start, folder and screen in memory (src/host/: the pictures deplaned after id's Huffman). Built from wolf3d/ as it is in the worktree, with the port's changes: id's files HOSTID
# (above).
HOSTCC     ?= cc
HOSTPORT   := $(wildcard src/port/*.c)
HOSTDEV    := $(wildcard src/host/*.c)
HOSTGOLD   := reference/oo2ref_golden.c reference/oo2ref_frames.c
HOSTCFLAGS := -x c -std=gnu89 -O1 -g -fcommon -funsigned-char -fshort-enums -fwrapv -fno-strict-aliasing \
              -fno-delete-null-pointer-checks -DOO2_HOST -DOO2_GOLDEN -include src/port/borland.h \
              -I$(HB)/src -Isrc/port -Isrc/host -idirafter $(HB)/shim
# Warnings that mean an assumption the host can't keep: a pointer held in a 16-bit integer, or a call to nothing
# declared (whose result would be taken as a 32-bit int).
HOSTWARN   := -Werror=int-to-pointer-cast -Werror=pointer-to-int-cast -Werror=implicit-function-declaration \
              -Werror=int-conversion
IDH        := $(wildcard wolf3d/WOLFSRC/*.H)

host: $(HB)/wolf3d

# id's files rewritten, each checked; their lower-case names (WL_MENU.C includes "wl_def.h") and Borland's empty
# headers in both cases (borland.h includes the real ones; -idirafter, so a real header of the same name wins).
$(HB)/src/.done: $(addprefix wolf3d/WOLFSRC/,$(addsuffix .C,$(HOSTID))) $(IDH) tools/host16.py | $(B)
	rm -rf $(HB)/src $(HB)/shim
	mkdir -p $(HB)/src $(HB)/shim/SYS
	python3 -I tools/host16.py rewrite $(HB)/src $(filter wolf3d/%,$^)
	for f in $(filter wolf3d/%,$^); do python3 -I tools/host16.py check $$f $(HB)/src/$$(basename $$f) || exit 1; done
	for f in $(HB)/src/*.H; do b=$$(basename $$f); l=$$(echo $$b | tr A-Z a-z); \
		[ -e $(HB)/src/$$l ] || ln -s $$b $(HB)/src/$$l; done   # on a file system that minds case
	for h in ALLOC CTYPE DOS ERRNO FCNTL IO MEM PROCESS STDIO STDLIB STRING VALUES DIR BIOS MATH TIME; do \
		: > $(HB)/shim/$$h.H; : > $(HB)/shim/$$(echo $$h | tr A-Z a-z).h; done   # id includes both <CONIO.H> and <conio.h>
	: > '$(HB)/shim/SYS\STAT.H'
	touch $@

# The golden checksums number states by name: every statetype object id's code defines, as compiled here.
$(HB)/oo2ref_states.c: $(HB)/src/.done reference/mkstates.py src/port/borland.h
	for f in $(HOSTID); do $(HOSTCC) $(HOSTCFLAGS) -w -E $(HB)/src/$$f.C || exit 1; done | python3 -I reference/mkstates.py > $@

# Made on the host from id's files: the float tables (the card has none) and US_RndT's table, from id's assembly
$(HB)/mktables: tools/mktables.c | $(B)
	mkdir -p $(HB)
	$(HOSTCC) -O1 -Wall -Werror -o $@ $< -lm
$(HB)/gen/tables.c: $(HB)/mktables
	mkdir -p $(HB)/gen
	$(HB)/mktables $@
$(HB)/gen/rndtable.c: wolf3d/WOLFSRC/ID_US_A.ASM tools/mkrndtable.py | $(B)
	mkdir -p $(HB)/gen
	python3 -I tools/mkrndtable.py $< $@
# id's palette, GAMEPAL.OBJ's 768 bytes, as C for both builds (W5, #14: the owner's decision 7), and the sign-on
# screen's 64,000 from SIGNON.OBJ, SIGNON.BIN, a file both builds read beside the data (the owner's decision 11;
# src/port/id_vl.c) (tools/omfdata.py)
$(HB)/gen/gamepal.c: wolf3d/WOLFSRC/OBJ/GAMEPAL.OBJ tools/omfdata.py | $(B)
	mkdir -p $(HB)/gen
	python3 -I tools/omfdata.py $< $@
$(B)/SIGNON.BIN: wolf3d/WOLFSRC/OBJ/SIGNON.OBJ tools/omfdata.py | $(B)
	python3 -I tools/omfdata.py $< $@
$(HB)/gen/atan.c: tools/mkatan.py | $(B)
	mkdir -p $(HB)/gen
	python3 -I tools/mkatan.py $@
HOSTGEN    := $(HB)/gen/rndtable.c $(HB)/oo2ref_states.c $(HB)/gen/gamepal.c

# WOLFTAB.BIN: the float tables and the atan2's separators, as one file that both builds read at start into a block,
# off the card's data bank (the owner's decision 2 on #11; tools/mktabfile.c, src/port/tables.c). Made from the
# generated C the unit tests test, by a host program linked with it.
$(HB)/mktabfile: tools/mktabfile.c $(HB)/gen/tables.c $(HB)/gen/atan.c src/port/oo2port.h
	$(HOSTCC) -O1 -Wall -Werror -Isrc/port -o $@ tools/mktabfile.c $(HB)/gen/tables.c $(HB)/gen/atan.c
$(B)/WOLFTAB.BIN: $(HB)/mktabfile
	$(HB)/mktabfile $@

$(HB)/wolf3d: $(HB)/src/.done $(HOSTPORT) $(HOSTDEV) $(HOSTGOLD) reference/oo2ref_tables.c $(HOSTGEN) \
		$(wildcard src/port/*.h src/host/*.h) Makefile
	$(HOSTCC) $(HOSTCFLAGS) -DOO2_TABLES -DOO2REF_GOLDEN_DUMP -DOO2_GOLDBUF $(HOSTWARN) -o $@ \
		$(addprefix $(HB)/src/,$(addsuffix .C,$(HOSTID))) $(HOSTPORT) $(HOSTDEV) $(HOSTGOLD) reference/oo2ref_tables.c $(HOSTGEN)

# The same without OO2_GOLDBUF: the golden checksums as the reference makes them, bit by bit with a linear search
# of the states, which make hostunit compares the buffered ones with (W4, #13)
$(HB)/wolf3d-plain: $(HB)/src/.done $(HOSTPORT) $(HOSTDEV) $(HOSTGOLD) reference/oo2ref_tables.c $(HOSTGEN) \
		$(wildcard src/port/*.h src/host/*.h) Makefile
	$(HOSTCC) $(HOSTCFLAGS) -DOO2_TABLES -DOO2REF_GOLDEN_DUMP $(HOSTWARN) -o $@ $(addprefix $(HB)/src/,$(addsuffix .C,$(HOSTID))) \
		$(HOSTPORT) $(HOSTDEV) $(HOSTGOLD) reference/oo2ref_tables.c $(HOSTGEN)

# The timing log: the same reference with -DOO2REF_TIMING, in a run of its own so the goldens stay as they are.
TIMING := $(B)/timing

timing: $(TIMING)/TIMING.BIN
	cd $(TIMING) && sha256sum -c $(CURDIR)/reference/goldens.sha256
	python3 -I tools/ref/timing.py $(TIMING)/TIMING.BIN

$(TIMING)/TIMING.BIN: $(REFSRC) tools/ref/goldens.sh tools/ref/inside.sh tools/ref/refkey.sh tools/data.md5 $(APPDATA) $(CONFIG) | $(B)
	python3 -I tools/wl6data.py check $(DATA)
	tools/ref/goldens.sh $$(cat reference/REF) $(TIMING) -DOO2REF_TIMING

$(B):
	mkdir -p $(B)

# W5's second pull request (#14: the owner's decision 9 on its plan; review V1): the reference's screens. The
# reference again with -DOO2REF_SHOTS (reference/oo2ref_shots.c): in DOSBox-X id's own VGA code draws the screens
# each of the screens' tests reaches (test/screens.test, test/menu.test, test/help.test), with what the test types
# less -ooshot, and each is kept as the VGA shows it, SHOTi.BIN, in build/refshots/<test>/. They must be
# reference/shots.sha256's, and no more: a screen the reference keeps that no SHA-256 pins fails too (refshots-pinned;
# review W3 on #14). make hosttest holds the host's screens to them.
REFSHOTS := $(B)/refshots
REFRUNS  := $(subst ; ,;,$(foreach r,$(SHOTRUNS),$(r)=$(shell $(call testargs,$(r)) | sed 's/ *-ooshot[ 0-9]*//');))
refshots-pinned = test "$$(cut -c67- reference/shots.sha256 | sort)" = \
	"$$(cd $(REFSHOTS) && find . -name 'SHOT*.BIN' | sed 's|^\./||' | sort)" || \
	{ echo "refshots: $(REFSHOTS)'s SHOT files are not the ones reference/shots.sha256 pins"; exit 1; }

refshots: $(REFSHOTS)/.done
	cd $(REFSHOTS) && sha256sum -c $(CURDIR)/reference/shots.sha256
	@$(refshots-pinned)

$(REFSHOTS)/.done: $(REFSRC) tools/ref/goldens.sh tools/ref/inside.sh tools/ref/refkey.sh tools/data.md5 $(APPDATA) $(CONFIG) \
		$(addprefix test/,$(addsuffix .test,$(SHOTRUNS))) Makefile | $(B)
	python3 -I tools/wl6data.py check $(DATA)
	OO2REF_RUNS="$(REFRUNS)" tools/ref/goldens.sh $$(cat reference/REF) $(REFSHOTS) -DOO2REF_SHOTS
	touch $@

# W6's first pull request (#15: the owner's decision 4 on its plan): the reference's 3D frames. The reference again
# with -DOO2REF_FRAMES (reference/oo2ref_frames.c): in DOSBox-X id's own renderer (its compiled scalers and WL_DR_A's
# ray cast, translated) draws every frame of demo 0, and each frame's view has a line in FRAMES.TXT, its CRC-32;
# FRAME0.BIN is the first frame's view. Both must be reference/frames.sha256's, and no more (refframes-pinned, as
# refshots'). make hosttest holds the host's frames of demo 0 to them.
REFFRAMES := $(B)/refframes
refframes-pinned = test "$$(cut -c67- reference/frames.sha256 | sort)" = \
	"$$(cd $(REFFRAMES) && ls FRAME*.* | sort)" || \
	{ echo "refframes: $(REFFRAMES)'s FRAME files are not the ones reference/frames.sha256 pins"; exit 1; }

refframes: $(REFFRAMES)/.done
	cd $(REFFRAMES) && sha256sum -c $(CURDIR)/reference/frames.sha256
	@$(refframes-pinned)

$(REFFRAMES)/.done: $(REFSRC) tools/ref/goldens.sh tools/ref/inside.sh tools/ref/refkey.sh tools/data.md5 $(APPDATA) $(CONFIG) Makefile | $(B)
	python3 -I tools/wl6data.py check $(DATA)
	OO2REF_DEMOS=1 tools/ref/goldens.sh $$(cat reference/REF) $(REFFRAMES) -DOO2REF_FRAMES
	touch $@

# The reference again with OO2REF_GOLDEN_DUMP: GOLDEN.BIN, the bytes each checksum covers, so that make hosttest can
# say which fields of a step differ. Its checksums must be the goldens'.
GOLDDUMP := $(B)/golddump

golddump: $(GOLDDUMP)/GOLDEN.BIN
	cd $(GOLDDUMP) && sha256sum -c $(CURDIR)/reference/goldens.sha256

$(GOLDDUMP)/GOLDEN.BIN: $(REFSRC) tools/ref/goldens.sh tools/ref/inside.sh tools/ref/refkey.sh tools/data.md5 $(APPDATA) $(CONFIG) | $(B)
	python3 -I tools/wl6data.py check $(DATA)
	tools/ref/goldens.sh $$(cat reference/REF) $(GOLDDUMP) -DOO2REF_GOLDEN_DUMP

# id's aim on the reference's own atan2 (newlib's soft float, in DOSBox-X), at the directions nearest each of the
# thresholds tools/mkatan.py finds, against the port's integer atan2.
ATANREF := $(B)/atanref

atanref: $(HB)/atantest tools/ref/atanref.c tools/ref/atanref.sh tools/ref/atanrun.sh tools/mkatan.py | $(B)
	mkdir -p $(ATANREF)
	python3 -I tools/mkatan.py $(ATANREF)/atan.c $(ATANREF)/NEAR.TXT
	tools/ref/atanrun.sh $(ATANREF)
	$(HB)/atantest $(ATANREF)/ATAN.TXT

# The host's tests never make the reference's runs themselves (they are heavy): each is checked
# to be there and up to date, or the test fails and says what to run.
current = $(MAKE) -s -q $(1) || { echo "host: $(1) is missing or older than its inputs: run make $(2)"; exit 1; }
REFCHECK = @$(call current,$(GOLDENS)/GOLDEN.TXT,goldens) && cd $(GOLDENS) && sha256sum --quiet -c $(CURDIR)/reference/goldens.sha256

# The run folder: the game data and WOLFTAB.BIN linked in, read-only, and CONFIG.WL6 copied, as id's Quit writes
# it back.
HOSTRUN := $(HB)/run
run-dir = mkdir -p $(1) && for f in $(APPDATA) $(B)/WOLFTAB.BIN $(B)/SIGNON.BIN; do ln -sf $(CURDIR)/$$f $(1)/ || exit 1; done && \
	cp --remove-destination $(CONFIG) $(1)/CONFIG.WL6
hostrun-dir = $(call run-dir,$(HOSTRUN))

# The host build's unit tests (plan step 3, #6), each against its reference, and the host's demo 0 step 0 against the
# golden. Then the four demos' lines and records by the host build (the golden checksums built with OO2_GOLDBUF, as
# the card's are: gathered into a buffer, one CRC, the states found by a binary search) against the same build without
# it (wolf3d-plain: as the reference makes them), so the card's way gives the reference's numbers (W4, #13). The game data is needed: a missing file fails. The run folder's files are written over each time.
# Also oo2link.py's --fartext on small files of its own (test/host/oo2linktest.py, W6, #15): the move, its refusals
# and the bank's last byte. And the gate's own files (#72): the workflow held to the sdlc scaffold's text
# (test/test_gate.py), and the builder image held to the reference's machine and the audit's compiler
# (test/host/buildertest.py).
HOSTUNITCC := $(HOSTCC) -O2 -std=gnu99 -ffp-contract=off -Isrc/port

$(HB)/atantest: test/host/atantest.c src/port/atan2.c $(HB)/gen/atan.c src/port/oo2port.h
	$(HOSTUNITCC) -DOO2_ATANTEST -o $@ test/host/atantest.c src/port/atan2.c $(HB)/gen/atan.c -lm
$(HB)/fixedtest: test/host/fixedtest.c src/port/fixed.c $(HB)/gen/tables.c
	$(HOSTUNITCC) -o $@ test/host/fixedtest.c src/port/fixed.c $(HB)/gen/tables.c
$(HB)/hufftest: test/host/hufftest.c src/port/huff.c
	$(HOSTUNITCC) -o $@ test/host/hufftest.c src/port/huff.c

hostunit: $(HB)/wolf3d $(HB)/wolf3d-plain $(B)/WOLFTAB.BIN $(B)/SIGNON.BIN $(HB)/atantest $(HB)/fixedtest $(HB)/hufftest $(APPDATA) $(CONFIG)
	$(REFCHECK)
	python3 -I tools/mkatan.py $(HB)/gen/atan.c
	$(HB)/atantest
	$(HB)/fixedtest
	$(HB)/hufftest $(DATA)/VGAHEAD.WL6 $(DATA)/VGAGRAPH.WL6 $(DATA)/VGADICT.WL6 $(HB)/huff.bin
	python3 -I test/host/hufftest.py $(DATA)/VGAHEAD.WL6 $(DATA)/VGAGRAPH.WL6 $(DATA)/VGADICT.WL6 $(HB)/huff.bin
	python3 -I test/host/rndtest.py $(HB)/gen/rndtable.c reference/id_us_a.S
	python3 -I test/host/oo2linktest.py tools/oo2link.py
	sh test/host/refkeytest.sh tools/ref/refkey.sh
	python3 -I test/test_gate.py
	python3 -I test/host/buildertest.py
	$(REFGIT) show $$(cat reference/REF):WOLFSRC/WL_INTER.C > $(HB)/WL_INTER.orig
	python3 -I test/host/partimes.py $(HB)/WL_INTER.orig wolf3d/WOLFSRC/WL_INTER.C
	$(hostrun-dir)
	cd $(HOSTRUN) && ../wolf3d -oostop 0 0
	python3 -I tools/ref/tables.py compare $(GOLDENS)/TABLES.BIN $(HOSTRUN)/TABLES.BIN
	head -1 $(GOLDENS)/GOLDEN.TXT | tr -d '\r' > $(HOSTRUN)/want.txt
	tr -d '\r' < $(HOSTRUN)/GOLDEN.TXT > $(HOSTRUN)/got.txt
	test -s $(HOSTRUN)/want.txt && cmp $(HOSTRUN)/want.txt $(HOSTRUN)/got.txt && echo "host: demo 0 step 0 matches the golden: $$(cat $(HOSTRUN)/got.txt)"
	cd $(HOSTRUN) && ../wolf3d -oolevel 3 7 > level.txt
	sed -n 's/^wolf: level 37 load golden 1 [0-9]* \([0-9a-f]\{8\}\)$$/0 0 \1/p' $(HOSTRUN)/level.txt > $(HOSTRUN)/levelgot.txt
	cmp $(HOSTRUN)/want.txt $(HOSTRUN)/levelgot.txt && echo "host: -oolevel 3 7 (E4M8 by NewGame and GameLoop) matches demo 0's step 0: $$(cat $(HOSTRUN)/levelgot.txt)"
	$(call run-dir,$(HB)/buf) && $(call run-dir,$(HB)/plain)
	$(HB)/wolf3d -oostates
	cd $(HB)/buf && ../wolf3d > out.txt
	cd $(HB)/plain && ../wolf3d-plain > out.txt
	test $$(grep -c ' end ' $(HB)/plain/GOLDEN.TXT) = 4 && test $$(grep -vc ' end ' $(HB)/plain/GOLDEN.TXT) -gt 0
	cmp $(HB)/plain/GOLDEN.TXT $(HB)/buf/GOLDEN.TXT && cmp $(HB)/plain/GOLDEN.BIN $(HB)/buf/GOLDEN.BIN && \
		echo "host: the buffered checksums (OO2_GOLDBUF) are the reference's, bit by bit with a linear search: $$(wc -l < $(HB)/buf/GOLDEN.TXT) lines, the four demos, and their records"

# W1's test (plan step 6, #6): the unit tests, then the four demos on the host, compared with the reference step by
# step; the first step that differs fails it, with the fields of the state that differ (tools/ref/golddiff.py).
# Then W5's (#14, review V1): each screens' test's run on the host, with every screen kept (-ooshot 0 to N), against
# the reference's screens (make refshots), by CRC and in every pixel and palette entry (tools/screencheck.py ref).
# Then W6's (#15): the same run's frames of demo 0, each frame's CRC against the reference's (make refframes), and
# its first frame in every pixel (tools/framecheck.py).
hosttest: hostunit $(B)/WOLFTAB.BIN $(B)/SIGNON.BIN tools/screencheck.py tools/framecheck.py
	@$(call current,$(GOLDDUMP)/GOLDEN.BIN,golddump) && cd $(GOLDDUMP) && sha256sum --quiet -c $(CURDIR)/reference/goldens.sha256
	@$(call current,$(REFSHOTS)/.done,refshots) && cd $(REFSHOTS) && sha256sum --quiet -c $(CURDIR)/reference/shots.sha256
	@$(refshots-pinned)
	@$(call current,$(REFFRAMES)/.done,refframes) && cd $(REFFRAMES) && sha256sum --quiet -c $(CURDIR)/reference/frames.sha256
	@$(refframes-pinned)
	$(hostrun-dir)
	rm -f $(HOSTRUN)/FRAMES.TXT $(HOSTRUN)/FRAME*.BIN
	cd $(HOSTRUN) && ../wolf3d
	python3 -I tools/ref/golddiff.py $(GOLDDUMP) $(HOSTRUN)
	python3 -I tools/framecheck.py $(REFFRAMES) $(HOSTRUN)
	for r in $(SHOTRUNS); do a=$$($(call testargs,$$r) | sed 's/ *-ooshot[ 0-9]*//'); \
		n=$$(echo "$$a" | sed -n 's/.*-ooscreens \([0-9]*\).*/\1/p'); test -n "$$n" || exit 1; \
		$(call run-dir,$(HB)/ref/$$r) && rm -f $(HB)/ref/$$r/SHOT*.BIN && \
		(cd $(HB)/ref/$$r && ../../wolf3d $$a -ooshot $$(seq -s ' ' 0 $$n) > screens.txt) && \
		python3 -I tools/screencheck.py ref $$r $(HB)/ref/$$r/screens.txt $(HB)/ref/$$r $(REFSHOTS)/$$r || exit 1; done

# The 16-bit audit (plan step 5, #6; docs/audit16.md): clang's syntax tree of id's files as the host compiles them,
# each place the card's 16-bit arithmetic and the host's could differ, against tools/audit16/reviewed.txt.
# In the gate's builder image, which holds the audit's compiler (WOLF_AUDIT_HERE), the pass runs in place.
AUDITIMG := $(if $(WOLF_AUDIT_HERE),here,wolf-audit16:$(shell sha256sum tools/audit16/Dockerfile | cut -c1-12))
audit16: $(HB)/src/.done
	test $(AUDITIMG) = here || docker image inspect $(AUDITIMG) >/dev/null 2>&1 || docker build -q -t $(AUDITIMG) tools/audit16
	python3 -I tools/audit16.py $(AUDITIMG) $(addprefix $(HB)/src/,$(addsuffix .C,$(HOSTID)))

# id's files under oocc (#11): compiled as the card compiles them, each after borland.h, as they are in wolf3d/
# (oocc's widths are Borland's, so the host's rewrite isn't wanted), without --warnings-as-errors (the owner's
# decision 6 on #11): tools/oocheck.py decides which warnings fail, against tools/oocheck/reviewed.txt. The port's
# own files, and the random table made for them, are compiled with --warnings-as-errors (--strict). The shim folder
# holds id's headers by their lower-case names too, and Borland's headers as empty files, upper case, as id
# includes them. It comes after the SDK's headers, so that where the file system doesn't mind case, <STDIO.H> is
# the SDK's stdio.h and borland.h's <stdio.h> isn't the empty STDIO.H. With the card's defines (OO2DEFS: W4, #13;
# W2's review, finding P4), so id's golden blocks are compiled as the card compiles them, and the golden checksums'
# own file, reference/oo2ref_golden.c, is with the port's.
OOB     := $(B)/oo
OOCC    := $(OO2SDK)/bin/cc65
OOFLAGS := -t oodos -O -W +port32 $(OO2DEFS) -DOO2_STACKSIZE=$(STACK)UL -I src/port -I src/oo2 -I $(OO2SDK)/include -I $(OOB)/src \
           -I $(OOB)/shim
OOIDSRC := $(addprefix wolf3d/WOLFSRC/,$(addsuffix .C,$(HOSTID)))
OOID    := $(addprefix $(OOB)/src/,$(addsuffix .C,$(HOSTID)))
OOPORT  := $(HOSTPORT) $(HB)/gen/rndtable.c $(HB)/gen/gamepal.c $(HB)/oo2ref_states.c reference/oo2ref_golden.c $(wildcard src/oo2/*.c)

# id's files, by links in a folder of their own, and each header by its lower-case name too where the file system
# minds case (WL_MENU.C includes "wl_def.h"); the port's files find id's headers here too. oocc looks for a quoted
# include beside the file first, and in wolf3d/WOLFSRC/ on a file system that ignores case, a lower-case name looked
# up once can stay bound to the file an editor's save has since replaced, which oocc finds and then can't open. The
# folder is made anew each time.
$(OOB)/src/.done: $(IDH) $(OOIDSRC) Makefile | $(B)
	rm -rf $(OOB)/src
	mkdir -p $(OOB)/src
	for f in $(IDH) $(OOIDSRC); do ln -s $(CURDIR)/$$f $(OOB)/src/ || exit 1; done
	for f in $(IDH); do l=$$(basename $$f | tr A-Z a-z); [ -e $(OOB)/src/$$l ] || ln -s $(CURDIR)/$$f $(OOB)/src/$$l || exit 1; done
	touch $@

$(OOB)/shim/.done: $(IDH) Makefile | $(B)
	mkdir -p $(OOB)/shim
	for f in $(IDH); do l=$$(basename $$f | tr A-Z a-z); ln -sfn $(CURDIR)/$$f $(OOB)/shim/$$l || exit 1; done
	for h in ALLOC CTYPE DOS ERRNO FCNTL IO MEM PROCESS STDIO STDLIB STRING VALUES DIR BIOS MATH TIME; do \
		: > $(OOB)/shim/$$h.H; done
	: > '$(OOB)/shim/SYS\STAT.H'
	touch $@

oocheck: $(OOB)/shim/.done $(OOB)/src/.done $(OOPORT) $(SDKDEP) | sdk
	@r=0; \
	python3 -I tools/oocheck.py $(OOCC) $(OOB)/id $(OOFLAGS) -- $(OOID) || r=1; \
	python3 -I tools/oocheck.py $(OOCC) $(OOB)/port --strict $(OOFLAGS) -- $(OOPORT) || r=1; \
	exit $$r

# H7 (#11): oocc and the host compiler agree on each of id's enum types: a C file made from id's headers as the
# host preprocesses them holds each type's size and signedness; oocc compiles it (its answers are read from the
# assembly), the host builds and runs it, and tools/enumcheck.py compares the two.
ENB := $(B)/enum

$(ENB)/enums.c: $(HB)/src/.done tools/enumcheck.py src/port/borland.h
	mkdir -p $(ENB)
	$(HOSTCC) $(HOSTCFLAGS) -w -E $(HB)/src/WL_DEF.H > $(ENB)/wl_def.i
	python3 -I tools/enumcheck.py gen $(ENB)/wl_def.i $@

enumcheck: $(ENB)/enums.c $(OOB)/shim/.done $(SDKDEP) | sdk
	$(OOCC) $(OOFLAGS) -I wolf3d/WOLFSRC -o $(ENB)/enums.s $(ENB)/enums.c
	$(HOSTCC) $(HOSTCFLAGS) -w -DOO2_ENUMMAIN -o $(ENB)/enums $(ENB)/enums.c
	python3 -I tools/enumcheck.py compare $(ENB)/enums.c $(ENB)/enums.s $(ENB)/enums

clean:
	rm -rf $(B)

# The reference cache (#70; reference/README.md, "The cache"): make clean leaves it, and this empties it.
refcache-clean:
	rm -rf $${XDG_CACHE_HOME:-$$HOME/.cache}/wolf-ref

.PHONY: all sdk data card run test demoview goldens timing golddump refshots refframes atanref host hostunit hosttest audit16 oocheck enumcheck clean \
	refcache-clean
