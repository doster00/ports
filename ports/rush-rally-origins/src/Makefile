# Compila o carregador rushrally (aarch64, glibc 2.41 / Debian 13 = dArkOS RG43H)
# make SYSROOT=/home/usuario/nsmbw/sysroot-trixie-arm64
SYSROOT ?= /home/usuario/nsmbw/sysroot-trixie-arm64
CC = aarch64-linux-gnu-gcc
OUT ?= ../build/rushrally
CFLAGS = --sysroot=$(SYSROOT) -O2 -g -Wall -Wno-unused-function -Wno-unused-parameter \
         -fno-omit-frame-pointer -I. -I$(SYSROOT)/usr/include/SDL2 -D_REENTRANT
LDFLAGS = --sysroot=$(SYSROOT) -L$(SYSROOT)/usr/lib/aarch64-linux-gnu -L$(SYSROOT)/lib/aarch64-linux-gnu \
          -Wl,-rpath-link,$(SYSROOT)/usr/lib/aarch64-linux-gnu -Wl,-rpath-link,$(SYSROOT)/lib/aarch64-linux-gnu \
          -Wl,--allow-shlib-undefined
LIBS = -Wl,--no-as-needed -lSDL2 -lGLESv2 -lz -lm -ldl -lpthread
SRC = main.c elf_loader.c bionic.c ndk.c jni.c glue.c egl_shim.c opensles_shim.c shadercache.c util.c error.c
OBJ = $(SRC:%.c=../build/obj/%.o)

$(OUT): $(OBJ)
	$(CC) -o $@ $(OBJ) $(LDFLAGS) $(LIBS)

../build/obj/%.o: %.c
	@mkdir -p ../build/obj
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -rf ../build/obj $(OUT)
