# Runs in the toolchain container. scripts/build.sh calls it after tools/split.py.
SHELL := /bin/bash
PROGRAMS := $(shell tail -n +2 config/programs.tsv | cut -f1)

# Written by tools/split.py: the objects of each program and the options of its files
-include $(PROGRAMS:%=build/saturn/%.mk)

# The default options. config/units.tsv overrides them per file.
CC1 := /opt/gcc-2.6.3/cc1
CC1FLAGS := -O2 -m2
AS := sh-elf-as -big --isa=sh2

programs: $(PROGRAMS:%=build/saturn/%.bin)

build/saturn/%.o: build/asm/%.s
	$(AS) -o $@ $<

# The original assembler filled alignment gaps in code with zeros, GNU as fills them with nop.
ZERO_FILL := sed -E 's/^\t\.align[ \t]+([0-9]+)[ \t]*$$/\t.p2align \1,0/'
# It also padded objects to a multiple of four. tools/split.py sets SATURN_END_ALIGN where that applies.
END_ALIGN := printf '\t.text\n\t.p2align 2,0\n'
define PROGRAM_RULES
build/saturn/$(1)/src/%.s: src/%.c Makefile
	@mkdir -p $$(dir $$@)
	cpp -DPROGRAM=$(1) -DPROGRAM_$(1) -undef -nostdinc -Iinclude -MMD -MP -MF $$(@:.s=.d) -MT $$@ $$< -o $$(@:.s=.i)
	$$(CC1) -quiet $$(CC1FLAGS) $$(@:.s=.i) -o $$(@:.s=.cc1.s)
	{ $$(ZERO_FILL) $$(@:.s=.cc1.s)$$(if $$(SATURN_END_ALIGN), && $$(END_ALIGN)); } > $$@
endef
$(foreach p,$(PROGRAMS),$(eval $(call PROGRAM_RULES,$(p))))

build/saturn/%.o: build/saturn/%.s
	$(AS) -o $@ $<

-include $(shell find $(PROGRAMS:%=build/saturn/%) -name '*.d' 2>/dev/null)

.SECONDEXPANSION:
build/saturn/%.elf: $$($$*_OBJS) build/saturn/%.ld
	sh-elf-ld -EB -T build/saturn/$*.ld -Map build/saturn/$*.map -o $@

build/saturn/%.bin: build/saturn/%.elf
	sh-elf-objcopy -O binary -j .text $< $@

.PHONY: programs
.DELETE_ON_ERROR:
.SECONDARY:
