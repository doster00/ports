# Compila o carregador wonderboy (aarch64, glibc 2.41 / Debian 13 = dArkOS RG43H)
SYSROOT ?= ~/nsmbw/sysroot-trixie-arm64
CC = aarch64-linux-gnu-gcc
OUT ?= ../build/wonderboy
CFLAGS = --sysroot=$(SYSROOT) -O2 -g -Wall -Wno-unused-function -Wno-unused-parameter \
         -fno-omit-frame-pointer -MMD -MP -I. -I$(SYSROOT)/usr/include/SDL2 -D_REENTRANT
LDFLAGS = --sysroot=$(SYSROOT) -L$(SYSROOT)/usr/lib/aarch64-linux-gnu -L$(SYSROOT)/lib/aarch64-linux-gnu \
          -Wl,-rpath-link,$(SYSROOT)/usr/lib/aarch64-linux-gnu -Wl,-rpath-link,$(SYSROOT)/lib/aarch64-linux-gnu \
          -Wl,--allow-shlib-undefined
LIBS = -Wl,--no-as-needed -lSDL2 -lGLESv2 -lz -lm -ldl -lpthread
SRC = main.c elf_loader.c bionic.c ndk.c jni.c util.c error.c gldebug.c
OBJ = $(SRC:%.c=../build/obj/%.o)
DEPS = $(OBJ:.o=.d)

$(OUT): $(OBJ)
	$(CC) -o $@ $(OBJ) $(LDFLAGS) $(LIBS)

../build/obj/%.o: %.c
	@mkdir -p ../build/obj
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -rf ../build/obj $(OUT)

-include $(DEPS)
