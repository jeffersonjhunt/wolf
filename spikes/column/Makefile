# S2: the scaled column. `make test` runs the host's check, then the card's (needs OO2SDK).
OO2SDK ?= $(error set OO2SDK to the OO-2 SDK 0.3.0)
SDK = $(OO2SDK)
B = build
GATE ?=

.PHONY: host card test clean
host: $(B)/hostcheck
	$(B)/hostcheck

$(B)/hostcheck: hostcheck.c colgen.c col.h | $(B)
	cc -O2 -Wall -Wextra -Werror -o $@ hostcheck.c colgen.c

$(B)/COLTEST.816: coltest.c colgen.c col.s col.h | $(B)
	$(SDK)/bin/cl65 -t oodos -O -Oi --asm-include-dir $(SDK)/include/ooclib -o $@ coltest.c colgen.c col.s os.lib

$(B)/column.test: column.test mktest.py | $(B)
	python3 -I mktest.py column.test $@

card: $(B)/COLTEST.816 $(B)/column.test
	$(SDK)/bin/oo2-mkcard --command COLTEST=$(B)/COLTEST.816 $(B)/column.img
	$(GATE) $(SDK)/bin/oo2-test --timeout 900 --transcript $(B)/t.log $(B)/column.img $(B)/column.test
	grep 'column:' $(B)/t.log

test: host card

$(B):
	mkdir -p $@

clean:
	rm -rf $(B)
