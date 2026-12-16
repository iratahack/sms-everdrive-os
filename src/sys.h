/* 
 * File:   system.h
 * Author: krik
 *
 * Created on November 13, 2013, 12:14 AM
 */

#ifndef SYSTEM_H
#define	SYSTEM_H

#include "types.h"
#include "fat.h"
#include "os.h"

//******************************************************************************sega spec
void gSetPal(u16 pal);
//******************************************************************************


void sysInit(void);
void gSetSGpal(void);
void sysJoyWait(void);
u16 sysJoyRead(void);

void gVsync(void) ASM_ABI;
u8 sysVdpStatus(void) ASM_ABI;
extern const u8 font_sms[];
void gSetFont(const u8 *ptr);
void gRepaint(void) ASM_ABI;

void gCleanScreen(void);
void gFillRect(u16 data, u8 x, u8 y, u8 w, u8 h);
void gDrawString(u8 *str, u8 x, u8 y);
void gAppendString(u8 *str);
void gConsPrint(u8 *str);
void gDrawString(u8 *str, u8 x, u8 y);
void gSetXY(u8 x, u8 y);
void gDrawStringCx(u8 *str, u8 y);
void gAppendHex8(u8 num);
void gAppendHex16(u16 num);
void gAppendHex16SW(u16 num);
void gAppendHex32(u32 num);
void gAppendNum(u32 num);
void gAppendStringMl(u8 *str, u16 len);
void gDrawStringMl(u8 *str, u8 x, u8 y, u16 len);
void gMoveXY(s8 x, s8 y);
void gAppendChar(u8 str);
void gDrawNum(u32 num, u8 x, u8 y);
u8 gScreenW(void);
u8 gScreenH(void);

void guiPrintError(u8 code);
u8 guiDrawBrowser(u8 full_repaint, u16 selector);
u8 guiDrawMenu(u8 *str[], u16 def_select);
void guiDrawForm(u16 x, u16 y, u16 w, u16 h);
u8 guiHexView(FatFullRecord *rec);
u8 guiGetMaxRows(void);

void sysMemSet(void *dst, u8 val, u16 len) ASM_ABI;
u8 sysMemIsFill(void *src, u8 val, u16 len) ASM_ABI;


extern u16 joy;

#ifdef SYS_SMS
#define JOY_B   0x0010
#define JOY_A   0x0020
#define JOY_SEL 0x00FE
#define JOY_STA 0x00FF
#define JOY_U   0x0001
#define JOY_D   0x0002
#define JOY_L   0x0004
#define JOY_R   0x0008
#endif


#endif	/* SYSTEM_H */

