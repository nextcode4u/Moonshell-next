XMP := codecs/xmp
INCLUDEDIRS += $(XMP)/include/libxmp-lite
SOURCES_C += $(filter-out $(XMP)/src/md5.c,$(wildcard $(XMP)/src/*.c $(XMP)/src/loaders/*.c))
build/$(NAME)/$(XMP)/%.o: CFLAGS += -DLIBXMP_STATIC -DLIBXMP_CORE_PLAYER -DLIBXMP_NO_DEPACKERS -DLIBXMP_NO_PROWIZARD
