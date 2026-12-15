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
#define OS_MAX_DIR_SIZE 512
#endif

#ifdef CART_EDMD
#define SYS_SMD
#define MOTO_ORDER
#define FAT_SEEK_STEP 1
#define OS_MAX_DIR_SIZE 1024
#endif

#ifdef CART_GBX
#define SYS_GBX
#define FAT_SEEK_STEP 64
#define OS_MAX_DIR_SIZE 1024
#endif

#endif	/* OS_H */

