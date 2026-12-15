/*
 * File:   main.c
 * Author: krikzz
 *
 * Created on 23.06.2010
 */


#include "fat.h"
#include "os.h"
#include "sys.h"
#include "str.h"
#include "disk.h"
#include "error.h"
#include "bios.h"



u8 browser(void);
//extern u8 cart_3e;

u8 tmp;
u8 bi_bank_is_empty(u8 cmp_val);
void bi_clean_ram_bank(u8 val);
void bi_set_ram_bank(u8 mask) ASM_ABI;



int main(void) {


    u8 resp;



    resp = osInit();


    if (resp == DISK_ERR_INIT) {
        resp = osStartGame();
    }

    if (resp) {
        guiPrintError(resp);
        for (;;)osUsbListener();
    }

    //bi_update_boot();
    for (;;) {
        resp = browser();
        guiPrintError(resp);
    }


}

void vb(void) {
}

void hb(void) {
}

void in(void) {
}


