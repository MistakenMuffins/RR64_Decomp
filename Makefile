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

$(BUILD)/src/%.egcs.s: src/%.c $(wildcard include/*.h)
	@mkdir -p $(dir $@)
	tools/egcs_cc.sh $< $@

# sn_fixup.py also inlines INCLUDE_ASM functions from asm/nonmatchings/.
$(BUILD)/src/%.sn.s: $(BUILD)/src/%.egcs.s tools/sn_fixup.py $(wildcard asm/nonmatchings/*/*.s)
	python3 tools/sn_fixup.py $< $@

$(BUILD)/src/%.obj: $(BUILD)/src/%.sn.s
	$(SN_AS) -q -G0 $< -o $@

$(BUILD)/src/%.o: $(BUILD)/src/%.obj tools/lnk2elf.py
	python3 tools/lnk2elf.py $< $@

# libmus, the SDK's music library, was built with gcc 2.7.2 and GNU as instead (docs/compiler.md):
#   cppn64 -> cc1n64 -> tools/libmus_fixup.py -> GNU as
LIBMUS_CPP := tools/vendor/sn272_0006/cppn64.exe -undef -I include -D_LANGUAGE_C -D__n64__ -D__GNUC__=2 \
              -DINCLUDE_ASM_USE_MACRO_INC=1
LIBMUS_CC  := tools/vendor/sn272_0006/cc1n64.exe -quiet -O2 -G0 -mips2 -mcpu=r4000 -mmips-as

$(BUILD)/src/libmus%.o: src/libmus%.c tools/libmus_fixup.py $(wildcard include/*.h) $(wildcard asm/nonmatchings/libmus*/*.s)
	@mkdir -p $(dir $@)
	$(LIBMUS_CPP) $< $(@:.o=.i)
	$(LIBMUS_CC) $(@:.o=.i) -o $(@:.o=.gcc.s)
	python3 tools/libmus_fixup.py $(@:.o=.gcc.s) $(@:.o=.gas.s)
	$(AS) -EB -mips2 -mabi=32 -G0 -O2 --no-pad-sections -I . -I include -o $@ $(@:.o=.gas.s)

$(BUILD)/%.o: %.bin
	@mkdir -p $(dir $@)
	$(OBJCOPY) -I binary -O elf32-tradbigmips -B mips $< $@

$(ELF): $(O_FILES) $(TARGET).ld
	$(LD) $(LDFLAGS) -o $@

$(ROM): $(ELF)
	$(OBJCOPY) -O binary $< $@
