NAME = flashboot
CHIP = 1
TWO_STAGE = -1
LIBC_SDIO = 3
OBJDIR = obj
LTO = 0

OBJS = $(OBJDIR)/app/start.o $(OBJDIR)/app/loader.o

include ../../build_sc6531.make

SYSDIR = ../../fpdoom
LDSCRIPT = $(SYSDIR)/sc6531e_fdl1.ld
APP_CFLAGS += -I$(SYSDIR) -marm -fPIE -fvisibility=hidden
LFLAGS := $(filter-out -Wl$(comma)--defsym$(comma)IMAGE_START=0x14000000,$(LFLAGS))
comma := ,

$(OBJDIR)/$(NAME).elf: $(OBJS)
	$(CC) $(LFLAGS) $(OBJS) -o $@

$(NAME).bin: $(OBJDIR)/$(NAME).elf
	$(OBJCOPY) -O binary -j .text $< $@
