EE_BIN = ForceUnlockV3_debug.elf

EE_OBJS = \
	main.o \
	ui.o \
	mecha_ops.o \
	pad.o \
	font_disp.o \
	font_med.o \
	font_semi.o \
	font_mono.o \
	sio2man_irx.o \
	padman_irx.o \
	mcman_irx.o \
	mcserv_irx.o \
	iomanX_irx.o \
	fileXio_irx.o \
	usbd_irx.o \
	usbhdfsd_irx.o \
	fu3proxy_irx.o \
	fu3_elf_blob.o

EE_INCS = -I$(PS2SDK)/ports/include -I$(PS2SDK)/ports/include/freetype2 -I$(GSKIT)/include
EE_CFLAGS = -O2 -Wall -Wextra -Werror
EE_LDFLAGS = -L$(PS2SDK)/ports/lib -L$(GSKIT)/lib
EE_LIBS = -lpad -lmc -lfileXio -lpatches -lfreetype -lpng -lz -lgskit -ldmakit -lm

all: ../ForceUnlockV3.elf

../ForceUnlockV3.elf: $(EE_BIN)
	$(EE_STRIP) -o $@ $<

font_disp.c: fonts/ChakraPetch-SemiBold.ttf
	$(PS2SDK)/bin/bin2c $< $@ font_disp

font_med.c: fonts/IBMPlexSans-Medium.ttf
	$(PS2SDK)/bin/bin2c $< $@ font_med

font_semi.c: fonts/IBMPlexSans-SemiBold.ttf
	$(PS2SDK)/bin/bin2c $< $@ font_semi

font_mono.c: fonts/IBMPlexMono-Medium.ttf
	$(PS2SDK)/bin/bin2c $< $@ font_mono

%_irx.c: $(PS2SDK)/iop/irx/%.irx
	$(PS2SDK)/bin/bin2c $< $@ $*_irx

fu3_elf_blob.c: fu3_elf.bin
	$(PS2SDK)/bin/bin2c $< $@ fu3_elf_blob

mecha_ops.o: protocol.h install_blobs.h blobs_606.h blobs_612.h blobs_600.h blobs_602.h blobs_604.h blobs_512.h blobs_506.h blobs_506mx.h blobs_504.h blobs_502.h blobs_500.h blobs_skiplogo.h blobs_cleanlogo.h blobs_600_mc0boot.h mecha_ops.h
ui.o: ui.h fu_logo.h mecha_ops.h pad.h

clean:
	rm -f $(EE_BIN) $(EE_OBJS) font_disp.c font_med.c font_semi.c font_mono.c \
	      sio2man_irx.c padman_irx.c mcman_irx.c mcserv_irx.c iomanX_irx.c fileXio_irx.c usbd_irx.c usbhdfsd_irx.c fu3_elf_blob.c

include $(PS2SDK)/samples/Makefile.pref
include $(PS2SDK)/samples/Makefile.eeglobal
