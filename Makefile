# Road Rash 64 (USA v1.0) matching build. Run inside WSL (Ubuntu):
#
#   make            build build/roadrash64.z64 and check it matches the retail ROM
#   make split      re-run splat (regenerates asm/, assets/, roadrash64.ld)
#   make clean      remove build/
#
# Needs: binutils-mips-linux-gnu, make, and splat in ~/rr64-venv
# (see README.md).

BASEROM  := baserom.us.z64
TARGET   := roadrash64
BUILD    := build
ROM      := $(BUILD)/$(TARGET).z64
ELF      := $(BUILD)/$(TARGET).elf

CROSS    := mips-linux-gnu-
AS       := $(CROSS)as
LD       := $(CROSS)ld
OBJCOPY  := $(CROSS)objcopy
PYTHON   := $(HOME)/rr64-venv/bin/python

ASFLAGS  := -EB -march=vr4300 -mabi=32 -G0 -I include --no-pad-sections
LDFLAGS  := -T $(TARGET).ld -T undefined_syms_auto.txt -T undefined_funcs_auto.txt -T include/boot_syms.ld \
            -Map $(BUILD)/$(TARGET).map --no-check-sections

# C goes through the original toolchain (docs/compiler.md):
#   egcs 1.1.0 -> tools/sn_fixup.py -> SN asn64 (Windows, run via WSL interop)
#   -> tools/lnk2elf.py -> ELF object for GNU ld
SN_AS    := tools/vendor/sn272_0006/asn64.exe

ASM_FILES := $(shell find asm -name '*.s' -not -path 'asm/nonmatchings/*')
C_FILES   := $(shell find src -name '*.c' 2>/dev/null)
HEADERS   := $(shell find include src -name '*.h')
BIN_FILES := $(shell find assets -name '*.bin')
O_FILES   := $(ASM_FILES:%.s=$(BUILD)/%.o) $(C_FILES:%.c=$(BUILD)/%.o) \
             $(BIN_FILES:%.bin=$(BUILD)/%.o)

.PHONY: all split clean
# Keep the per-step C outputs in build/src/ for inspection.
.SECONDARY:
all: $(ROM)
	@sha1sum --quiet -c $(TARGET).sha1 && echo "$(ROM): OK, matches the retail ROM"

split:
	$(PYTHON) -m splat split $(TARGET).yaml

clean:
	rm -rf $(BUILD)

$(BUILD)/%.o: %.s include/macro.inc
	@mkdir -p $(dir $@)
	$(AS) $(ASFLAGS) -o $@ $<

$(BUILD)/src/%.egcs.s: src/%.c $(HEADERS)
	@mkdir -p $(dir $@)
	tools/egcs_cc.sh $< $@

# sn_fixup.py also inlines INCLUDE_ASM functions from asm/nonmatchings/.
$(BUILD)/src/%.sn.s: $(BUILD)/src/%.egcs.s tools/sn_fixup.py symbol_addrs.txt $(wildcard asm/nonmatchings/*/*/*.s)
	python3 tools/sn_fixup.py $< $@

$(BUILD)/src/%.obj: $(BUILD)/src/%.sn.s
	$(SN_AS) -q -G0 $< -o $@

$(BUILD)/src/%.o: $(BUILD)/src/%.obj tools/lnk2elf.py
	python3 tools/lnk2elf.py $< $@

# libmus, the SDK's music library, was built with gcc 2.7.2 and GNU as 2.6 instead (docs/compiler.md).
# The gcc driver runs its own cpp, cc1 and that as; -B says where they are.
LIBMUS_CC := tools/vendor/gcc-2.7.2/gcc -Btools/vendor/gcc-2.7.2/ -Btools/vendor/binutils-2.6/ -c -O2 -G0 \
             -mips2 -mcpu=r4000 -nostdinc -I include -I src -D_LANGUAGE_C

$(BUILD)/src/audio/libmus/%.o: src/audio/libmus/%.c $(HEADERS) $(wildcard asm/nonmatchings/audio/libmus/*/*.s)
	@mkdir -p $(dir $@)
	$(LIBMUS_CC) -o $@ $<

# n_audio, the SDK's audio library under libmus: the same tools and flags.
$(BUILD)/src/audio/n_audio/%.o: src/audio/n_audio/%.c $(HEADERS) $(wildcard asm/nonmatchings/audio/n_audio/*/*.s)
	@mkdir -p $(dir $@)
	$(LIBMUS_CC) -o $@ $<

$(BUILD)/%.o: %.bin
	@mkdir -p $(dir $@)
	$(OBJCOPY) -I binary -O elf32-tradbigmips -B mips $< $@

$(ELF): $(O_FILES) $(TARGET).ld
	$(LD) $(LDFLAGS) -o $@

$(ROM): $(ELF)
	$(OBJCOPY) -O binary $< $@
