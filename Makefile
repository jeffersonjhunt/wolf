# One Off Wolfenstein's build, card, run and test, by the OO-2 SDK. After oocs's examples/starter and gs-hello, and
# DOOM's build.
#
#   make OO2SDK=...   (or export OO2SDK once; docs/BUILD.md). The SDK's version must be the one README.md pins.
#   make            build/WOLF3D.816, its map and its labels, linked with the SDK's OOGS (oogs.lib)
#   make data       fetch the game data from where WOLF_DATA_URI says into private/, and check each file's size and
#                   MD5 against tools/data.md5; fetches nothing if private/ already matches
#   make card       build/wolf.img: the SDK's OODOS card, with WOLF.OOF mounted as WOLF: at boot and made the current
#                   folder; on it WOLF3D.APP, the bundle (COMMAND.816 and the data files)
#   make run        boot that card in the emulator: type WOLF3D at the prompt (Ctrl-] then q to quit)
#   make test       the card's test, headless (test/wolf.test); GATE="<oocs>/tools/gate.sh LOG" runs it under the
#                   machine's gate lock
#   make goldens    the golden reference (reference/README.md): id's code as imported, built for DOS in a container,
#                   plays id's four demos in DOSBox-X; its checksums and tables go to build/goldens/ and are checked
#                   against reference/goldens.sha256. GATE as for make test
#   make host       build/host/wolf3d: id's code with the port's changes, built on this machine with oocc's widths,
#                   headless (docs/w1-host-plan.md)
#   make timing     the reference again, built with its timing log (reference/oo2ref_timing.c), into build/timing/:
#                   its checksums must be the goldens', and tools/ref/timing.py says whether the chaingun's sound
#                   ends where a model in game tics puts it (docs/w1-host-plan.md, section 3). GATE as for make test
#   make clean
#
# The card carries the game data: it is for testing only, never published or released (CLAUDE.md).

# The SDK's tools are prerequisites too, so a new SDK rebuilds everything. Taken before the line below, so that
# clean and data, which need no SDK, still run without one.
SDKDEP := $(if $(OO2SDK),$(OO2SDK)/bin/cl65 $(OO2SDK)/bin/oo2-mkcard)
OO2SDK ?= $(error set OO2SDK to the SDK's folder, the one holding bin/ and README.txt; docs/BUILD.md)

# The SDK's version this port builds with: the first "OO-2 SDK x.y.z" in README.md.
SDKPIN := $(shell sed -n 's/.*OO-2 SDK \([0-9][0-9.]*[0-9]\).*/\1/p' README.md | head -n 1)

NAME   := WOLF3D
SRC    := src/wolf3d.c
CFLAGS := -t oodos -O --warnings-as-errors
B      := build
GEN    := $(B)/gen
DATA   := private
GATE   ?=

# The data files (tools/data.md5): CONFIG.WL6 is id's settings, kept outside the bundle (spec.md, "Saves and
# settings"); the others go in WOLF3D.APP.
WL6     := $(shell sed -n 's/^[0-9a-f]\{32\} *[0-9]* *\([A-Z0-9]*\.WL6\)$$/\1/p' tools/data.md5)
CONFIG  := $(DATA)/CONFIG.WL6
APPDATA := $(filter-out $(CONFIG),$(addprefix $(DATA)/,$(WL6)))

all: $(B)/$(NAME).816

# A step that fails leaves nothing behind for the next make to take as done.
.DELETE_ON_ERROR:

# The SDK is the one README.md pins: its share/oo2/sdk.conf says its version.
sdk:
	@v=$$(sed -n 's/^VERSION=//p' $(OO2SDK)/share/oo2/sdk.conf 2>/dev/null); \
	test -n "$(SDKPIN)" || { echo "sdk: README.md pins no 'OO-2 SDK x.y.z'"; exit 1; }; \
	test "$$v" = "$(SDKPIN)" || { echo "sdk: OO2SDK is version '$$v', README.md pins $(SDKPIN) (docs/BUILD.md)"; exit 1; }

# The game data: fetched only by "make data", never by a build. A build without it fails and says what to do.
data:
	python3 -I tools/wl6data.py fetch $(DATA)

$(DATA)/%.WL6:
	@echo "no $@: run make data, or put your own copy there (docs/BUILD.md, 'The game data')"; exit 1

# The data files' names and sizes, for the program to check them on the card
$(GEN)/wl6files.h: tools/data.md5 tools/wl6data.py | $(B)
	mkdir -p $(GEN)
	python3 -I tools/wl6data.py header $@

# cl65 finds the compiler, assembler and linker beside itself, and os.h, gs.h, the libraries and oodos.cfg in the
# SDK's include/, lib/ and cfg/. OOGS comes with the SDK: oogs.lib, named after the sources, as os.lib is. -m writes
# the map, -Ln the labels (the debugger's --symbols).
$(B)/$(NAME).816: $(SRC) $(GEN)/wl6files.h Makefile $(SDKDEP) | sdk $(B)
	$(OO2SDK)/bin/cl65 $(CFLAGS) -I $(GEN) -m $(B)/$(NAME).map -Ln $(B)/$(NAME).lbl -o $@ $(SRC) oogs.lib os.lib

# WOLF.OOF: a read-only OOFS volume of its own (spike S3), as DOOM's GAMES.OOF. On it, WOLF3D.APP: an OODOS bundle (a
# folder flagged as one, run by its COMMAND.816) holding the program and the data (spec.md, "What it is"). The shell
# finds WOLF3D.APP in the current folder when WOLF3D is typed, so the card makes WOLF: current. Made from the data,
# so as private as it. The data is checked first: a wrong file stops the build.
$(B)/WOLF.OOF: $(B)/$(NAME).816 $(APPDATA) $(CONFIG) tools/data.md5 tools/wl6data.py Makefile $(SDKDEP) | sdk $(B)
	python3 -I tools/wl6data.py check $(DATA)
	rm -f $@
	$(OO2SDK)/bin/mkfs.oofs -s 8M -L WOLF -q $@
	$(OO2SDK)/bin/oofs $@ mkdir :WOLF3D.APP
	$(OO2SDK)/bin/oofs $@ cp $(B)/$(NAME).816 :WOLF3D.APP/COMMAND.816
	$(OO2SDK)/bin/oofs $@ settype :WOLF3D.APP/COMMAND.816 X816
	for f in $(APPDATA); do $(OO2SDK)/bin/oofs $@ cp $$f :WOLF3D.APP/$$(basename $$f) || exit 1; done
	$(OO2SDK)/bin/oofs $@ flags :WOLF3D.APP +bundle

# id's settings in SYSTEM:/Data/WOLF3D/, outside the bundle (spec.md, "Saves and settings")
$(B)/wolf.img: $(B)/WOLF.OOF $(CONFIG) Makefile $(SDKDEP) | sdk
	$(OO2SDK)/bin/oo2-mkcard --file WOLF.OOF=$(B)/WOLF.OOF --put Data/WOLF3D/CONFIG.WL6=$(CONFIG) \
		--run 'MOUNT WOLF: WOLF.OOF -RO' --run 'CD WOLF:' $@

card: $(B)/wolf.img

run: $(B)/wolf.img
	$(OO2SDK)/bin/oo2-run $(B)/wolf.img

test: $(B)/wolf.img test/wolf.test
	rm -f $(B)/test.log
	$(GATE) $(OO2SDK)/bin/oo2-test --transcript $(B)/test.log $(B)/wolf.img test/wolf.test

# The golden reference: built from wolf3d/ as imported (the git tree reference/REF names), never from the working
# tree, so later changes to id's code can't move the goldens. From the game data: build/ only.
GOLDENS := $(B)/goldens

goldens: $(GOLDENS)/GOLDEN.TXT
	cd $(GOLDENS) && sha256sum -c $(CURDIR)/reference/goldens.sha256
	python3 -I tools/ref/tables.py check $(GOLDENS)/TABLES.BIN

$(GOLDENS)/GOLDEN.TXT: $(filter-out reference/README.md reference/goldens.sha256,$(wildcard reference/*)) tools/ref/goldens.sh tools/ref/inside.sh $(APPDATA) $(CONFIG) | $(B)
	$(GATE) tools/ref/goldens.sh $$(cat reference/REF) $(GOLDENS)

# The host build (docs/w1-host-plan.md): id's files, rewritten at build time to oocc's widths (tools/host16.py,
# checked by its own test as it runs), with oocc's plain char and enums, and the port's replacements for id's
# assembly and Borland's library (src/port/) and the headless devices (src/host/). Built from wolf3d/ as it is
# in the worktree, with the port's changes. HOSTID are id's files it compiles; the others (ID_MM, ID_PM, ID_VL,
# ID_IN, ID_VH, ID_SD, WL_SCALE and the .ASM files) are the machine's, replaced.
HOSTCC     ?= cc
HB         := $(B)/host
HOSTID     := WL_MAIN WL_TEXT WL_MENU WL_INTER WL_GAME WL_PLAY WL_DEBUG WL_DRAW WL_STATE WL_AGENT WL_ACT1 WL_ACT2 \
              ID_CA ID_US_1
HOSTPORT   := $(wildcard src/port/*.c)
HOSTDEV    := $(wildcard src/host/*.c)
HOSTGOLD   := reference/oo2ref_golden.c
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
# headers (borland.h includes the real ones).
$(HB)/src/.done: $(addprefix wolf3d/WOLFSRC/,$(addsuffix .C,$(HOSTID))) $(IDH) tools/host16.py | $(B)
	rm -rf $(HB)/src $(HB)/shim
	mkdir -p $(HB)/src $(HB)/shim/SYS
	python3 -I tools/host16.py rewrite $(HB)/src $(filter wolf3d/%,$^)
	for f in $(filter wolf3d/%,$^); do python3 -I tools/host16.py check $$f $(HB)/src/$$(basename $$f) || exit 1; done
	for f in $(HB)/src/*.H; do b=$$(basename $$f); l=$$(echo $$b | tr A-Z a-z); \
		[ -e $(HB)/src/$$l ] || ln -s $$b $(HB)/src/$$l; done   # on a file system that minds case
	for h in ALLOC CTYPE DOS ERRNO FCNTL IO MEM PROCESS STDIO STDLIB STRING VALUES DIR BIOS MATH TIME CONIO; do \
		: > $(HB)/shim/$$h.H; done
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
$(HB)/gen/atan.c: tools/mkatan.py | $(B)
	mkdir -p $(HB)/gen
	python3 -I tools/mkatan.py $@
HOSTGEN    := $(HB)/gen/tables.c $(HB)/gen/rndtable.c $(HB)/gen/atan.c $(HB)/oo2ref_states.c

$(HB)/wolf3d: $(HB)/src/.done $(HOSTPORT) $(HOSTDEV) $(HOSTGOLD) reference/oo2ref_tables.c $(HOSTGEN) \
		$(wildcard src/port/*.h src/host/*.h) Makefile
	$(HOSTCC) $(HOSTCFLAGS) -DOO2_TABLES $(HOSTWARN) -o $@ $(addprefix $(HB)/src/,$(addsuffix .C,$(HOSTID))) \
		$(HOSTPORT) $(HOSTDEV) $(HOSTGOLD) reference/oo2ref_tables.c $(HOSTGEN)

# The timing log: the same reference with -DOO2REF_TIMING, in a run of its own so the goldens stay as they are.
TIMING := $(B)/timing

timing: $(TIMING)/TIMING.BIN
	cd $(TIMING) && sha256sum -c $(CURDIR)/reference/goldens.sha256
	python3 -I tools/ref/timing.py $(TIMING)/TIMING.BIN

$(TIMING)/TIMING.BIN: $(filter-out reference/README.md reference/goldens.sha256,$(wildcard reference/*)) tools/ref/goldens.sh tools/ref/inside.sh $(APPDATA) $(CONFIG) | $(B)
	$(GATE) tools/ref/goldens.sh $$(cat reference/REF) $(TIMING) -DOO2REF_TIMING

$(B):
	mkdir -p $(B)

# The host build's unit tests (plan step 3), each against its reference, and the host's demo 0 step 0 against the
# golden. The game data is needed: a missing file fails. (make hosttest, plan step 6, runs the four demos.) The
# run folder's files are written over each time (wolf3d truncates GOLDEN.TXT and TABLES.BIN).
HOSTUNITCC := $(HOSTCC) -O2 -std=gnu99 -ffp-contract=off -Isrc/port

$(HB)/atantest: test/host/atantest.c src/port/atan2.c $(HB)/gen/atan.c src/port/oo2port.h
	$(HOSTUNITCC) -DOO2_ATANTEST -o $@ test/host/atantest.c src/port/atan2.c $(HB)/gen/atan.c -lm
$(HB)/fixedtest: test/host/fixedtest.c src/port/fixed.c $(HB)/gen/tables.c
	$(HOSTUNITCC) -o $@ test/host/fixedtest.c src/port/fixed.c $(HB)/gen/tables.c
$(HB)/hufftest: test/host/hufftest.c src/port/huff.c
	$(HOSTUNITCC) -o $@ test/host/hufftest.c src/port/huff.c

hostunit: $(HB)/wolf3d $(HB)/atantest $(HB)/fixedtest $(HB)/hufftest $(GOLDENS)/GOLDEN.TXT $(APPDATA) $(CONFIG)
	python3 -I tools/mkatan.py $(HB)/gen/atan.c
	$(HB)/atantest
	$(HB)/fixedtest
	$(HB)/hufftest $(DATA)/VGAHEAD.WL6 $(DATA)/VGAGRAPH.WL6 $(DATA)/VGADICT.WL6 $(HB)/huff.bin
	python3 -I test/host/hufftest.py $(DATA)/VGAHEAD.WL6 $(DATA)/VGAGRAPH.WL6 $(DATA)/VGADICT.WL6 $(HB)/huff.bin
	python3 -I test/host/rndtest.py $(HB)/gen/rndtable.c reference/id_us_a.S
	mkdir -p $(HB)/run
	for f in $(APPDATA) $(CONFIG); do ln -sf $(CURDIR)/$$f $(HB)/run/ || exit 1; done
	cd $(HB)/run && ../wolf3d -oostop 0 0
	python3 -I tools/ref/tables.py compare $(GOLDENS)/TABLES.BIN $(HB)/run/TABLES.BIN
	head -1 $(GOLDENS)/GOLDEN.TXT | tr -d '\r' > $(HB)/run/want.txt
	tr -d '\r' < $(HB)/run/GOLDEN.TXT > $(HB)/run/got.txt
	test -s $(HB)/run/want.txt && cmp $(HB)/run/want.txt $(HB)/run/got.txt && echo "host: demo 0 step 0 matches the golden: $$(cat $(HB)/run/got.txt)"

clean:
	rm -rf $(B)

.PHONY: all sdk data card run test goldens timing host hostunit clean
