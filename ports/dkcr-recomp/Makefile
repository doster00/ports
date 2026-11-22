# Builds the recompiled code + minimal runtime. Objects go to BUILD (keep it on a native filesystem:
# compiling 50 MB of C from /mnt/d is slow). CC/CFLAGS can be overridden for the ARM64 cross build.
CC      ?= gcc
OPT     ?= -O1
BUILD   ?= build
# DEFS: extra defines from the command line, e.g. DEFS=-DPPC_TRACE (function-entry trace)
DEFS    ?=
override CFLAGS += $(OPT) -fno-strict-aliasing -fwrapv -Irt -Igen -w $(DEFS)
GEN     := $(wildcard gen/recomp_*.c) gen/table.c
RT      := $(wildcard rt/*.c)
OBJ     := $(patsubst gen/%.c,$(BUILD)/%.o,$(GEN)) $(patsubst rt/%.c,$(BUILD)/%.o,$(RT))

$(BUILD)/selftest: $(OBJ)
	$(CC) -o $@ $(OBJ) -lm -lz

$(BUILD)/%.o: gen/%.c rt/ppc.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@
$(BUILD)/%.o: rt/%.c rt/ppc.h rt/hle.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@
$(BUILD):
	mkdir -p $@
