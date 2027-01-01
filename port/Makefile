BLOCKSDS ?= /opt/blocksds/core
NAME := moonshell-next
GAME_TITLE := Moonshell-next
GAME_SUBTITLE := Media player
GAME_AUTHOR := nextcode4u
ifeq ($(ALARM),1)
NAME := moonshell-alarm
GAME_SUBTITLE := Morning timer
SOURCEDIRS := alarm
SOURCES_C += source/wave.c
else ifeq ($(PROBE),1)
NAME := moonshell-probe
GAME_SUBTITLE := Storage probe
SOURCEDIRS := probe
SOURCES_C += source/plugins.c
LIBDIRS += $(BLOCKSDS)/libs/version
else ifeq ($(RECORDER),1)
NAME := moonshell-recorder
GAME_SUBTITLE := Voice recorder
SOURCEDIRS := recorder
else
SOURCES_C += $(wildcard codecs/wma/*.c) probe/alignment.c
build/$(NAME)/codecs/wma/%.c.o: CFLAGS += -Icodecs/wma -include codecs/wma/platform.h -fwrapv -fno-strict-aliasing
MAD := ../source/arm9/source/plugin/Sound/libmp3
VIDEO := ../source/arm9/source/plugin/Video/libmpeg2
OGG := ../source/arm9/source/plugin/Sound/libogg
SOURCES_C += $(wildcard $(OGG)/*.c)
SOURCES_S := $(VIDEO)/motion_comp_arm_s.s
DEFINES := -DMOONSHELL_NEXT
SOURCES_C += $(addprefix $(MAD)/,bit.c fixed.c frame.c huffman.c layer12.c layer3.c stream.c synth.c timer.c)
SOURCES_C += $(wildcard $(VIDEO)/*.c)
INCLUDEDIRS := $(MAD)
GME := ../source/arm9/source/plugin/Sound/libgme
GME_DIRS := $(GME) $(wildcard $(GME)/format_*)
SOURCES_CPP += $(addprefix $(GME)/disabled/,Fir_Resampler.cpp Nsfe_Emu.cpp Dual_Resampler.cpp Gym_Emu.cpp Vgm_Emu.cpp Vgm_Emu_Impl.cpp Ym2413_Emu.cpp Ym2612_Emu.cpp Snes_Spc.cpp Spc_Cpu.cpp Spc_Dsp.cpp Spc_Emu.cpp)
build/$(NAME)/$(GME)/disabled/%.o: CXXFLAGS += -std=gnu++14
SOURCES_CPP += $(foreach dir,$(GME_DIRS),$(wildcard $(dir)/*.cpp))
INCLUDEDIRS += $(GME_DIRS)
CXXFLAGS := -fstack-usage -fno-exceptions -fno-rtti -marm -O2
LIBS := -lmm9 -lnds9 -lm
LIBDIRS := $(BLOCKSDS)/libs/maxmod $(BLOCKSDS)/libs/version
CFLAGS := -marm -O3 -fstack-usage
include codecs/Makefile.inc
endif
ifneq ($(NAME),moonshell-next)
SOURCES_C += source/labels.c source/settings.c source/tiles.c
endif
# Rebuild the matching Maxmod ARM7 on the supported toolchain. Other SDKs
# use their packaged ARM7 and the portable directory reader.
SDK_VERSION := $(strip $(shell cat "$(BLOCKSDS)/version.txt" 2>/dev/null))
ifeq ($(SDK_VERSION),v2.1.0)
ARM7ELF := build/arm7_maxmod.elf
endif
include $(BLOCKSDS)/sys/default_makefiles/rom_arm9/Makefile

$(ROM): $(ARM7ELF)
ifeq ($(ARM7ELF),build/arm7_maxmod.elf)
$(ARM7ELF): arm7/source/main.c arm7/Makefile.generic
	$(MAKE) -C arm7 -f Makefile.generic NAME=maxmod USE_MAXMOD=1 \
		BUILDDIR=../build/arm7 ELF=../$@ BLOCKSDS="$(BLOCKSDS)"
endif

ifeq ($(NAME),moonshell-next)
build/$(NAME)/source/loader.s.o: build/homebrew-loader/load.bin
build/homebrew-loader/load.bin: tools/build_homebrew_loader.py $(wildcard third_party/nds-bootloader/source/* third_party/nds-bootloader/arm9code/* third_party/nds-bootloader/bootstub/*.s) third_party/nds-bootloader/load.ld
	python3 tools/build_homebrew_loader.py --blocksds "$(BLOCKSDS)" --tools "$(ARM_NONE_EABI_PATH)"
endif
