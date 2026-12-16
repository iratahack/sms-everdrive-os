HOME_Z80 ?= sdcc-4.6.0/bin
CC = $(HOME_Z80)/sdcc
AS = $(HOME_Z80)/sdasz80
LD = $(CC)
MAKEBIN = $(HOME_Z80)/makebin

CFLAGS ?= -mz80 --opt-code-speed
ASFLAGS = -l
LDFLAGS = -mz80 --data-loc 0xc000 --no-std-crt0


SRC_S_SMS = bios_msed.s sys_sms_a.s font_sms.s
SRC_C_SMS = $(wildcard *.c)

OBJ_SMS = $(SRC_S_SMS:.s=_sms.rel)
OBJ_SMS += $(SRC_C_SMS:.c=_sms.rel)

PRJ_NAME = iratahack
.PHONY: all clean

all: $(PRJ_NAME).mso

$(PRJ_NAME).mso: $(PRJ_NAME).ihx
	$(MAKEBIN) -s 32768 < $(PRJ_NAME).ihx > $(PRJ_NAME).mso

$(PRJ_NAME).ihx: $(OBJ_SMS)
	$(LD) $(LDFLAGS) $(OBJ_SMS) -o $(PRJ_NAME).ihx

%_sms.rel : %.c
	$(CC) $(CFLAGS) -D CART_MSED -c $< -o $@

%_sms.rel : %.s
	$(AS) $(ASFLAGS) -o $@ $<

clean:
	$(RM) *.rel
	$(RM) *.sym
	$(RM) *.asm
	$(RM) *.lst
	$(RM) *.o
	$(RM) *.ihx
	$(RM) *.smx
	$(RM) *.mso
	$(RM) *.lk
	$(RM) *.noi
	$(RM) *.map

font_sms_sms.rel: font_sms.bin
$(OBJ_SMS): $(wildcard *.h)
