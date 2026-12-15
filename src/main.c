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

    for (;;) {
        resp = browser();
        guiPrintError(resp);
    }


}


