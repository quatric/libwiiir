ifeq ($(filter test irdb,$(MAKECMDGOALS)),)
ifeq ($(strip $(DEVKITPPC)),)
$(error "Please set DEVKITPPC in your environment. export DEVKITPPC=<path to>devkitPPC")
endif
endif

PREFIX  := $(DEVKITPPC)/bin/powerpc-eabi-
CC      := $(PREFIX)gcc
AR      := $(PREFIX)ar
LIBOGC  ?= $(DEVKITPRO)/libogc2/wii

CFLAGS  := -O2 -Wall -Wextra -DGEKKO -DHW_RVL -mrvl -mcpu=750 -meabi -mhard-float \
           -Iinclude -I$(LIBOGC)/include -I$(DEVKITPRO)/portlibs/ppc/include

SRCS    := $(wildcard source/*.c)
OBJS    := $(patsubst source/%.c,build/%.o,$(SRCS))
LIB     := lib/libwiiir.a

all: $(LIB)

$(LIB): $(OBJS)
	@mkdir -p lib
	@rm -f $@
	$(AR) rcs $@ $(OBJS)

build/%.o: source/%.c source/ir_platform.h include/ir_wii.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

install: $(LIB)
	@mkdir -p $(DESTDIR)$(DEVKITPRO)/portlibs/ppc/lib $(DESTDIR)$(DEVKITPRO)/portlibs/ppc/include
	cp $(LIB) $(DESTDIR)$(DEVKITPRO)/portlibs/ppc/lib/
	cp include/ir_wii.h $(DESTDIR)$(DEVKITPRO)/portlibs/ppc/include/

clean:
	rm -rf build lib

# host test of the encoders, the .ir reader and the database (no devkitPro needed)
test:
	@mkdir -p build
	cc -Wall -Wextra -fsanitize=address,undefined -Iinclude -Isource tests/ir_test.c \
	   source/ir_encode.c source/ir_file.c source/ir_db.c -lz -o build/ir_test
	build/ir_test

# irdb.dat from a Flipper-IRDB checkout: make irdb IRDB=path/to/Flipper-IRDB
IRDB ?= Flipper-IRDB
irdb:
	@mkdir -p build
	cc -O2 -Wall -Wextra -Iinclude -Isource tools/irdb_dat.c source/ir_encode.c source/ir_file.c -lz -o build/irdb_dat
	build/irdb_dat "$(IRDB)" irdb.dat

.PHONY: all install clean test irdb
