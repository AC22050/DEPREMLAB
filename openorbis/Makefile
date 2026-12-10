# DEPREM LAB - OpenOrbis PS4 Toolchain ile .pkg uretimi (SABLON)
#
# !!! DOGRULANMADI !!!  Bu dosya, OpenOrbis'in hello_world / SDL2 ornek Makefile yapisina gore yazildi; ancak
# yazildigi ortamda OpenOrbis arac zinciri, clang/lld ve .NET (PkgTool) bulunmadigi icin HIC CALISTIRILMADI.
# Ilk kullanimda su sirayla ilerle:
#   1) OpenOrbis'in 'extra/setup-project.sh' (ya da 'samples/' icindeki SDL2 ornegi) ile bir proje iskeleti olustur.
#   2) O iskeletin Makefile'ini bununla YAN YANA ac. Ayirt eden satirlar (LIBS, -I/-L yollari, create-* arguman
#      adlari, PkgTool adi) sende farkliysa SENIN iskeletinin degerlerini kullan; bu dosyadakileri degil.
#   3) sce_sys/ (param.sfo, icon0.png vb.) klasorunu iskeletten kopyala; ben uretmedim.
#
# Gereken: OO_PS4_TOOLCHAIN ortam degiskeni (OpenOrbis kok dizini), SDL2 PS4 portu (SDL-PS4 / PacBrew).

ifndef OO_PS4_TOOLCHAIN
$(error OO_PS4_TOOLCHAIN ayarli degil. Ornek: export OO_PS4_TOOLCHAIN=$$HOME/OpenOrbis/PS4Toolchain)
endif

TOOLCHAIN  := $(OO_PS4_TOOLCHAIN)
SRC        := ../../src
TARGET     := deprem-lab
# 36 karakter: 6+1+9+3+1+16
CONTENT_ID := IV0000-DPRM00001_00-DEPREMLAB0000000
INTDIR     := build

CFILES := $(SRC)/sim.c $(SRC)/ui.c $(SRC)/pal_file.c $(SRC)/soft.c $(SRC)/pal_sdl.c
OBJS   := $(patsubst $(SRC)/%.c,$(INTDIR)/%.o,$(CFILES))

# SDL2'nin PS4 portunun baslik/kutuphane yolu. SDL ornek Makefile'indaki degerleri buraya kopyala:
SDL_INC  ?= -I$(TOOLCHAIN)/include/SDL2
SDL_LIBS ?= -lSDL2

CC := clang
LD := ld.lld
CFLAGS := --target=x86_64-pc-freebsd12-elf -fPIC -funwind-tables -c -O2 -std=gnu99 \
          -isysroot $(TOOLCHAIN) -isystem $(TOOLCHAIN)/include $(SDL_INC) -DDL_OPENORBIS
LIBS   := $(SDL_LIBS) -lc -lkernel
LDFLAGS := -m elf_x86_64 -pie --script $(TOOLCHAIN)/link.x --eh-frame-hdr -L$(TOOLCHAIN)/lib $(LIBS) $(TOOLCHAIN)/lib/crt1.o

.PHONY: all clean
all: $(INTDIR)/eboot.bin

$(INTDIR)/%.o: $(SRC)/%.c
	@mkdir -p $(INTDIR)
	$(CC) $(CFLAGS) $< -o $@

$(INTDIR)/$(TARGET).elf: $(OBJS)
	$(LD) $(OBJS) -o $@ $(LDFLAGS)

$(INTDIR)/eboot.bin: $(INTDIR)/$(TARGET).elf
	$(TOOLCHAIN)/bin/linux/create-fself -in=$< -out=$(INTDIR)/$(TARGET).oelf --eboot "$@" --paid 0x3800000000000011

# .pkg: gp4 proje dosyasi + PkgTool. Arac adlari/bayraklari surume gore degisebilir -> iskeletinle karsilastir.
pkg: $(INTDIR)/eboot.bin
	cd $(INTDIR) && $(TOOLCHAIN)/bin/linux/create-gp4 -out pkg.gp4 --content-id=$(CONTENT_ID) --files "eboot.bin sce_sys/param.sfo sce_sys/icon0.png"
	cd $(INTDIR) && $(TOOLCHAIN)/bin/linux/PkgTool.Core pkg_build pkg.gp4 .
	@echo ".pkg dosyasi $(INTDIR)/ icinde olusmali"

clean:
	rm -rf $(INTDIR)
