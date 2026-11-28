.RECIPEPREFIX = >
# Build FREECAS.EXE (graphical desktop) with OpenWatcom.
#
#   make WATCOM=/path/to/openwatcom

WATCOM ?= /opt/watcom
export WATCOM
CC      = $(WATCOM)/binl/wcc
LK      = $(WATCOM)/binl/wlink
CFLAGS  = -ml -2 -zq -bt=dos -os -w3
OBJS    = src/gfx.obj src/desktop.obj
TARGET  = freecas.exe

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(OBJS)
> WATCOM="$(WATCOM)" $(LK) "@$(WATCOM)/binl/wlink.lnk" system dos name $@ file {$(OBJS)} library clibl,mathl libpath "$(WATCOM)/lib286/dos" option stack=16384

src/%.obj: src/%.c src/gfx.h
> $(CC) $(CFLAGS) -i="$(WATCOM)/h" -fo=$@ $<

clean:
> rm -f src/*.obj $(TARGET)
