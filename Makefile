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

ASFLAGS  := -EB -march=vr4300 -mabi=32 -G0 -I include
LDFLAGS  := -T $(TARGET).ld -T undefined_syms_auto.txt -T undefined_funcs_auto.txt -T include/boot_syms.ld \
            -Map $(BUILD)/$(TARGET).map --no-check-sections

ASM_FILES := $(shell find asm -name '*.s')
BIN_FILES := $(shell find assets -name '*.bin')
O_FILES   := $(ASM_FILES:%.s=$(BUILD)/%.o) $(BIN_FILES:%.bin=$(BUILD)/%.o)

.PHONY: all split clean
all: $(ROM)
	@sha1sum --quiet -c $(TARGET).sha1 && echo "$(ROM): OK, matches the retail ROM"

split:
	$(PYTHON) -m splat split $(TARGET).yaml

clean:
	rm -rf $(BUILD)

$(BUILD)/%.o: %.s include/macro.inc
	@mkdir -p $(dir $@)
	$(AS) $(ASFLAGS) -o $@ $<

$(BUILD)/%.o: %.bin
	@mkdir -p $(dir $@)
	$(OBJCOPY) -I binary -O elf32-tradbigmips -B mips $< $@

$(ELF): $(O_FILES) $(TARGET).ld
	$(LD) $(LDFLAGS) -o $@

$(ROM): $(ELF)
	$(OBJCOPY) -O binary $< $@
