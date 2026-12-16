; Console font (1 KB), included as a binary. Referenced from C as
; extern const u8 font_sms[];
.area	_CODE
.globl	_font_sms
_font_sms:
.incbin	"font_sms.bin"
