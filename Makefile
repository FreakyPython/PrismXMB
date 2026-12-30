TARGET = prismxmb
OBJS = main.o stub.o exports.o

# Build a plugin (.prx) instead of a game (EBOOT.PBP)
BUILD_PRX = 1
PRX_EXPORTS = exports.exp

CFLAGS = -O2 -G0 -Wall
ASFLAGS = $(CFLAGS)
LDFLAGS = -nostartfiles
LIBS = -lpspsystemctrl_user

PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
