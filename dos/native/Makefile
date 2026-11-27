.RECIPEPREFIX = >
# Build FREECAS.EXE for 16-bit DOS with OpenWatcom.
#
#   make WATCOM=/path/to/openwatcom
#
# On FreeDOS, use BUILD.BAT instead.

WATCOM ?= /opt/watcom
export WATCOM
export INCLUDE = $(WATCOM)/h
CC      = $(WATCOM)/binl/wcc
LK      = $(WATCOM)/binl/wlink
CFLAGS  = -ms -0 -zq -bt=dos -os -w3
OBJS    = src/main.obj src/line.obj src/cmds.obj
TARGET  = freecas.exe

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(OBJS)
> WATCOM="$(WATCOM)" $(LK) "@$(WATCOM)/binl/wlink.lnk" system dos name $@ file {$(OBJS)} library clibs libpath "$(WATCOM)/lib286/dos" option stack=8192

src/%.obj: src/%.c src/freecas.h
> $(CC) $(CFLAGS) -i="$(WATCOM)/h" -fo=$@ $<

clean:
> rm -f src/*.obj $(TARGET)
