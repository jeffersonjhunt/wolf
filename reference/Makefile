# The golden reference: id's Wolfenstein 3D as imported (wolf3d/), built for DOS with gcc-ia16 (reference/README.md).
# Run inside the reference image by tools/ref/goldens.sh. SRC is id's WOLFSRC folder with oo2ref.patch applied;
# OUT is where the objects and WOLFREF.EXE go. OO2REF_TABLES makes it write TABLES.BIN at start-up (oo2ref_tables.c).
SRC ?= src
OUT ?= out
REF := $(dir $(lastword $(MAKEFILE_LIST)))

CC  := ia16-elf-gcc
# id's code was built by Borland C++ 3.0 for the 286 in the medium model: far code, near data.
CFLAGS := -x c -mcmodel=medium -march=i286 -Os -fno-short-enums -fno-strict-aliasing -fwrapv -fno-aggressive-loop-optimizations -fno-delete-null-pointer-checks \
          -DOO2REF -DOO2REF_TABLES -include $(REF)oo2ref.h -I$(REF) -I$(SRC) -idirafter $(OUT)/shim -w $(EXTRA)
ASFLAGS := -mcmodel=medium -march=i286 $(EXTRA)

# The files of id's WOLF3D.PRJ, less Borland's startup (C0.ASM, H_LDIV.ASM: gcc-ia16 brings its own) and
# WOLFHACK.C/WHACK_A.ASM (the floor and ceiling experiment, which nothing calls).
CSRC := WL_MAIN WL_TEXT WL_MENU WL_INTER WL_GAME WL_PLAY WL_DEBUG WL_DRAW WL_SCALE WL_STATE WL_AGENT \
        WL_ACT1 WL_ACT2 ID_CA ID_IN ID_MM ID_PM ID_SD ID_US_1 ID_VH ID_VL
ASRC := wl_asm wl_dr_a wl_draw_a id_sd_a id_us_a id_vh_a id_vl_a
OBJS := $(addprefix $(OUT)/,$(addsuffix .o,$(CSRC) $(ASRC) oo2ref_lib oo2ref_golden oo2ref_tables oo2ref_states gamepal signon))
# EXTRA=-DOO2REF_TIMING (make timing) adds the timing log (oo2ref_timing.c); the goldens' build has no EXTRA.
OBJS += $(if $(findstring OO2REF_TIMING,$(EXTRA)),$(OUT)/oo2ref_timing.o)
# EXTRA=-DOO2REF_SHOTS (make refshots) adds the screens (oo2ref_shots.c); the goldens' build has none of it.
OBJS += $(if $(findstring OO2REF_SHOTS,$(EXTRA)),$(OUT)/oo2ref_shots.o)
# EXTRA=-DOO2REF_FRAMES (make refframes) adds the demos' frames (oo2ref_frames.c); the goldens' build has none of it.
OBJS += $(if $(findstring OO2REF_FRAMES,$(EXTRA)),$(OUT)/oo2ref_frames.o)

SHIMS := ALLOC CTYPE DOS ERRNO FCNTL IO MEM PROCESS STDIO STDLIB STRING VALUES DIR BIOS MATH TIME

all: $(OUT)/WOLFREF.EXE

$(OUT)/shim/.done:
	mkdir -p $(OUT)/shim
	for h in $(SHIMS); do : > $(OUT)/shim/$$h.H; : > $(OUT)/shim/$$(echo $$h | tr A-Z a-z).h; done
	: > '$(OUT)/shim/SYS\STAT.H'
	# id's code includes some of its own headers in lower case (WL_MENU.C: "wl_def.h"); DOS didn't mind.
	for f in $(SRC)/*.H; do b=$$(basename $$f); ln -sf $$f $(OUT)/shim/$$(echo $$b | tr A-Z a-z); done
	touch $@

$(OUT)/%.o: $(SRC)/%.C $(OUT)/shim/.done $(REF)oo2ref.h
	$(CC) $(CFLAGS) -c $< -o $@

$(OUT)/oo2ref_%.o: $(REF)oo2ref_%.c $(OUT)/shim/.done $(REF)oo2ref.h
	$(CC) $(CFLAGS) -c $< -o $@

# The golden checksum numbers states by name: every statetype object id's code defines, as compiled.
$(OUT)/oo2ref_states.c: $(OUT)/shim/.done $(REF)mkstates.py
	for f in $(CSRC); do $(CC) $(CFLAGS) -E $(SRC)/$$f.C || exit 1; done | python3 -I $(REF)mkstates.py > $@
$(OUT)/oo2ref_states.o: $(OUT)/oo2ref_states.c
	$(CC) $(CFLAGS) -c $< -o $@

$(OUT)/%.o: $(REF)%.S
	$(CC) $(ASFLAGS) -c $< -o $@

# GAMEPAL.OBJ and SIGNON.OBJ are Borland objects (OMF): their bytes become C arrays.
$(OUT)/gamepal.S: $(SRC)/OBJ/GAMEPAL.OBJ $(REF)omf2c.py
	python3 -I $(REF)omf2c.py $< $@
$(OUT)/signon.S: $(SRC)/OBJ/SIGNON.OBJ $(REF)omf2c.py
	python3 -I $(REF)omf2c.py $< $@
$(OUT)/gamepal.o $(OUT)/signon.o: $(OUT)/%.o: $(OUT)/%.S
	$(CC) $(ASFLAGS) -c $< -o $@

$(OUT)/WOLFREF.EXE: $(OBJS)
	$(CC) -mcmodel=medium -march=i286 $(OBJS) -li86 -lm -Wl,-Map=$(OUT)/WOLFREF.MAP -o $@

clean:
	rm -rf $(OUT)

.PHONY: all clean
