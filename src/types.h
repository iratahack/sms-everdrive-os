/* 
 * File:   types.h
 * Author: krik
 *
 * Created on November 13, 2013, 12:45 AM
 */

#ifndef TYPES_H
#define	TYPES_H

#define s8      signed char
#define s16     short
#define s32     long

#define u8      unsigned char
#define u16     unsigned short
#define u32     unsigned long
#define u64     unsigned long long

/*
 * Functions implemented in hand-written asm (bios_msed.s, sys_sms_a.s) take
 * their arguments on the stack and return 8-bit values in L (the SDCC 3.3 ABI).
 * SDCC >= 4.x defaults to the register based __sdcccall(1), so the prototypes
 * of those functions must be marked explicitly.
 */
#if defined(__SDCC_VERSION_MAJOR) && (__SDCC_VERSION_MAJOR >= 4)
#define ASM_ABI __sdcccall(0)
#else
#define ASM_ABI
#endif


#endif	/* TYPES_H */

