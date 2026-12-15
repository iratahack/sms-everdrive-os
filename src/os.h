/* 
 * File:   os.h
 * Author: krik
 *
 * Created on November 13, 2013, 1:02 AM
 */

#ifndef OS_H
#define	OS_H

#include "types.h"
#include "fat.h"

u8 osInit(void);
void osUsbListener(void);
u8 osFileMenu(FatFullRecord *rec);
void *osMallocRam(u16 size);
void osReleaseRam(u16 size);
u16 osRamFree(void);

/* RAM kept free for the temporary osMallocRam buffers (the largest set is the
 * 512 byte sector plus a FatFullRecord of favorites add, about 750 bytes).
 * fat_init gives the directory list all the pool beyond this. */
#define OS_RAM_RESERVE 1024
u8 osStartGame(void);
u8 osMainMenu(void);

/* Favorites: the browser keeps the path of the directory it shows (browser.c).
 * br_path_valid is 0 when the path did not fit in br_path. */
#define OS_PATH_MAX 256
extern u8 br_path[OS_PATH_MAX];
extern u8 br_path_valid;
u8 osExitBrowser(void);
u16 osGetDate(void);
u16 osGetTime(void);


#ifdef CART_MSED
#define SYS_SMS
#define FAT_SEEK_STEP 64
#endif

#endif	/* OS_H */

