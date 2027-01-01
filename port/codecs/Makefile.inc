XMP := codecs/xmp
INCLUDEDIRS += $(XMP)/include/libxmp-lite
SOURCES_C += $(filter-out $(XMP)/src/md5.c,$(wildcard $(XMP)/src/*.c $(XMP)/src/loaders/*.c))
build/$(NAME)/$(XMP)/%.o: CFLAGS += -DLIBXMP_STATIC -DLIBXMP_CORE_PLAYER -DLIBXMP_NO_DEPACKERS -DLIBXMP_NO_PROWIZARD

FAAD := codecs/faad
SOURCES_C += $(wildcard $(FAAD)/libfaad/*.c)
INCLUDEDIRS += $(FAAD)/include
build/$(NAME)/$(FAAD)/%.o: CFLAGS += -I$(FAAD)/libfaad -DHAVE_STDINT_H=1 -DHAVE_STRING_H=1 -DHAVE_STRINGS_H=1 -DHAVE_INTTYPES_H=1 -DHAVE_SYS_TYPES_H=1 -DFIXED_POINT -DLC_ONLY_DECODER -DDISABLE_SBR -DPACKAGE_VERSION='"2.11.4"' -fwrapv

OPUS := codecs/opus
SOURCES_C += $(wildcard $(OPUS)/src/*.c $(OPUS)/silk/*.c $(OPUS)/celt/*.c)
build/$(NAME)/$(OPUS)/%.o: CFLAGS += -I$(OPUS)/include -I$(OPUS)/silk -I$(OPUS)/celt -DOPUS_BUILD -DOPUS_ARM_INLINE_EDSP -DOPUS_ARM_INLINE_ASM -DVAR_ARRAYS -DFIXED_POINT=1 -DDISABLE_FLOAT_API -DENABLE_HARDENING -fwrapv -Os

WV := codecs/wavpack
SOURCES_C += $(wildcard $(WV)/src/*.c)
build/$(NAME)/$(WV)/%.o: CFLAGS += -I$(WV)/include -Os -fwrapv

AVC := codecs/h264bsd
SOURCES_C += $(wildcard $(AVC)/*.c)
build/$(NAME)/$(AVC)/%.o: CFLAGS += -O3 -fwrapv

VPX := codecs/vpx
SOURCES_C += $(shell find $(VPX) -name '*.c' | sort)
build/$(NAME)/$(VPX)/%.o: CFLAGS += -I$(VPX) -std=gnu11 -DCLOCK_MONOTONIC=0 -fwrapv -O3

XV := codecs/xvid
SOURCES_C += $(filter-out $(XV)/motion/estimation_gmc.c,$(wildcard $(XV)/*.c $(XV)/*/*.c))
SOURCES_S += $(XV)/dct/simple_idct_armv5te.s $(XV)/image/colour.s $(XV)/image/colour_tables.s $(XV)/utils/mem_transfer_arm.s
build/$(NAME)/$(XV)/%.o: CFLAGS += -std=gnu11 -fcommon -fwrapv -O3
