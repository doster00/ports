# wdloader: our front end (src/) over gmloader-next's ELF loader, bionic bridges and fake JNI.
# Built natively on the device (aarch64, the image's SDL2): tools/build-on-device.sh.
GML     ?= third_party/gmloader-next
ARCH    ?= aarch64-linux-gnu
CXX     ?= g++
PKG_CONFIG ?= pkg-config
LLVM_INC ?= /usr/include
OPTM    ?= -O2

GEN_DIR := $(GML)/build/$(ARCH)/thunks/libc
LIBC_TABS := $(GEN_DIR)/impl_header.h $(GEN_DIR)/impl_tab.h

INC := -Isrc -Isrc/compat -I$(GML) -I$(GML)/thunks -I$(GML)/loader -I$(GML)/jni -I$(GEN_DIR) -I$(GML)/3rdparty/stb
CXXFLAGS := -std=gnu++2a -fuse-cxa-atexit $(shell $(PKG_CONFIG) sdl2 --cflags) $(INC) $(OPTM) \
            -Wno-strict-aliasing -Werror=return-type -MMD
LIBS := -pthread -lm -lrt -ldl -lbsd -lzip $(shell $(PKG_CONFIG) sdl2 --libs) $(shell $(PKG_CONFIG) zlib --libs)

# gmloader-next sources we reuse (not gmloader/: that is the GameMaker runner front end)
GML_SRCS := $(wildcard $(GML)/loader/*.cpp) $(wildcard $(GML)/thunks/libc/*.cpp) \
            $(wildcard $(GML)/thunks/khronos/*.cpp) $(wildcard $(GML)/thunks/zlib/*.cpp) \
            $(wildcard $(GML)/jni/*.cpp) $(wildcard $(GML)/jni/classes/*.cpp)
WD_SRCS  := $(wildcard src/*.cpp)
OBJ := $(patsubst %.cpp,build/%.o,$(WD_SRCS) $(GML_SRCS))

all: port/welldweller/wdloader

port/welldweller/wdloader: $(LIBC_TABS) $(OBJ)
	$(CXX) $(OPTM) -Wl,--gc-sections -o $@ $(OBJ) $(LIBS)

build/%.o: %.cpp $(LIBC_TABS)
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) -c $< -o $@

# gmloader-next generates the bionic->glibc symbol table from its libc bridges (needs python3-clang)
$(LIBC_TABS) &:
	@mkdir -p $(GEN_DIR)
	cd $(GML) && python3 scripts/generate_libc.py $(ARCH) --llvm-includes $(LLVM_INC)

clean:
	rm -rf build port/welldweller/wdloader

-include $(OBJ:.o=.d)
.PHONY: all clean
