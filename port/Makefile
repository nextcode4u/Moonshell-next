BLOCKSDS ?= /opt/blocksds/core
NAME := moonshell-next
GAME_TITLE := Moonshell-next
GAME_SUBTITLE := Media player
GAME_AUTHOR := nextcode4u
ifeq ($(PROBE),1)
NAME := moonshell-probe
GAME_SUBTITLE := Storage probe
SOURCEDIRS := probe
else ifeq ($(RECORDER),1)
NAME := moonshell-recorder
GAME_SUBTITLE := Voice recorder
SOURCEDIRS := recorder
else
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
SOURCES_CPP += $(foreach dir,$(GME_DIRS),$(wildcard $(dir)/*.cpp))
INCLUDEDIRS += $(GME_DIRS)
CXXFLAGS := -fno-exceptions -fno-rtti -marm -O2
LIBS := -lmm9 -lnds9 -lm
LIBDIRS := $(BLOCKSDS)/libs/maxmod $(BLOCKSDS)/libs/version
CFLAGS := -marm -O3
endif
include $(BLOCKSDS)/sys/default_makefiles/rom_arm9/Makefile
