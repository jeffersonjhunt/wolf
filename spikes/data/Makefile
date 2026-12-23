# S3: reading the game data. The README says what each target does.
#
#   make OO2SDK=...   (or export it: docs/BUILD.md)
#   make check        the data's layout against id's source (the version check)
#   make card         build/s3.img: the SDK's card with WOLF.OOF, the .WL6 files, mounted as WOLF: at boot
#   make test         run S3DATA on the card headless, then compare its CRCs with the host's
#   make clean
#
# The card carries the game data: it is for testing only, never published (CLAUDE.md).

OO2SDK ?= $(error set OO2SDK to the SDK's folder; docs/BUILD.md)
DATA   := ../../private
B      := build
WL6    := AUDIOHED AUDIOT GAMEMAPS MAPHEAD VGADICT VGAGRAPH VGAHEAD VSWAP
FILES  := $(addprefix $(DATA)/,$(addsuffix .WL6,$(WL6)))

.DELETE_ON_ERROR:
.PHONY: all check card test clean

all: $(B)/S3DATA.816

$(B):
	mkdir -p $@

# A missing file fails here, with make's own message: never a skip.
$(FILES):
	@echo "s3: no game data: $@ (docs/BUILD.md, 'The game data')"; exit 1

$(B)/S3DATA.816: s3data.c Makefile | $(B)
	$(OO2SDK)/bin/cl65 -t oodos -O -Oi -o $@ s3data.c os.lib

$(B)/WOLF.OOF: $(FILES) | $(B)
	rm -f $@
	$(OO2SDK)/bin/mkfs.oofs -s 4M -L WOLF -q $@
	for f in $(FILES); do $(OO2SDK)/bin/oofs $@ cp $$f :$$(basename $$f) || exit 1; done

$(B)/s3.img: $(B)/S3DATA.816 $(B)/WOLF.OOF
	rm -f $@
	$(OO2SDK)/bin/oo2-mkcard --command S3DATA=$(B)/S3DATA.816 --file WOLF.OOF=$(B)/WOLF.OOF \
		--run 'MOUNT WOLF: WOLF.OOF -RO' $@

$(B)/s3.test: wolfdata.py $(FILES) | $(B)
	python3 -I wolfdata.py mktest $(DATA) $@

check: $(FILES)
	python3 -I wolfdata.py check $(DATA)

card: $(B)/s3.img

test: check $(B)/s3.img $(B)/s3.test
	rm -f $(B)/t.log
	$(OO2SDK)/bin/oo2-test --timeout 900 --transcript $(B)/t.log $(B)/s3.img $(B)/s3.test
	python3 -I wolfdata.py compare $(DATA) $(B)/t.log

clean:
	rm -rf $(B)
