# S1: the ray cast in C, on the card and on the host (README.md).
#
#   make host     the host build and its 1,000 views (build/host.out)
#   make card     the OO-2 program and its card (build/raycast.img)
#   make test     both, the card run in the emulator (build/card.log), then compare.py
#   make ubsan    the host build under the undefined-behaviour and address sanitisers
#
# Needs OO2SDK (the SDK 0.3.0 folder) for the card. Run the card test under the machine's gate lock.

B       := build
HOSTCC  ?= cc
HOSTFLAGS := -std=c99 -O2 -Wall -Wextra -Werror -DCOUNTSTEPS
OOFLAGS := -t oodos -O --warnings-as-errors
SRC     := ray.c main.c
TIMEOUT ?= 1800

.PHONY: all host card test ubsan clean
all: host card

$(B):
	mkdir -p $(B)

$(B)/mktables: mktables.c | $(B)
	$(HOSTCC) -std=c99 -O2 -Wall -Werror -o $@ mktables.c -lm

$(B)/tables.c: $(B)/mktables
	$(B)/mktables $@

$(B)/raycast: $(SRC) ray.h $(B)/tables.c
	$(HOSTCC) $(HOSTFLAGS) -I. -o $@ $(SRC) $(B)/tables.c

$(B)/host.out: $(B)/raycast
	$(B)/raycast > $@

host: $(B)/host.out

$(B)/RAYCAST.816: $(SRC) ray.h $(B)/tables.c
	@test -n "$(OO2SDK)" || { echo "OO2SDK is not set (docs/BUILD.md)"; exit 1; }
	$(OO2SDK)/bin/cl65 $(OOFLAGS) -I. -o $@ $(SRC) $(B)/tables.c os.lib

$(B)/raycast.img: $(B)/RAYCAST.816
	rm -f $@
	$(OO2SDK)/bin/oo2-mkcard --command RAYCAST=$(B)/RAYCAST.816 $@

card: $(B)/raycast.img

$(B)/card.log: $(B)/raycast.img raycast.test
	$(OO2SDK)/bin/oo2-test --timeout $(TIMEOUT) --transcript $@ $(B)/raycast.img raycast.test

test: $(B)/host.out $(B)/card.log
	python3 -I compare.py $(B)/host.out $(B)/card.log

ubsan: $(SRC) ray.h $(B)/tables.c
	$(HOSTCC) $(HOSTFLAGS) -O1 -g -fsanitize=undefined,address -fno-sanitize-recover=all -I. -o $(B)/raycast-ubsan \
	    $(SRC) $(B)/tables.c
	$(B)/raycast-ubsan > $(B)/ubsan.out
	cmp $(B)/host.out $(B)/ubsan.out || { echo "ubsan: the sanitised build's views differ"; exit 1; }
	@echo "ubsan: clean, same views"

clean:
	rm -rf $(B)
