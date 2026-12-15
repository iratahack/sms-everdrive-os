
#include "types.h"
#include "fat.h"
#include "sys.h"
#include "bios.h"
#include "error.h"
#include "disk.h"
#include "str.h"
#include "os.h"

#ifdef CART_MSED


#define OS_SAVE_FILE_SIZE 16384
#define OS_EMPTY_RAM_BYTE 0
#define SAVE_DIR "/SAVE"

#define CFG_CDM_MAP 8
#define CFG_ROM_WE_OFF 32
#define CFG_SMS_MODE 64

typedef struct {
    u8 file_name[256];
    u8 sync_name[256];
    u8 run_cfg;
    u16 crc;
} RomInfo;


void bi_update_os_usb(void);


void bi_set_rom_bank(u8 bank) ASM_ABI;
void bi_set_ram_bank(u8 bank) ASM_ABI;


u8 osSelectGame(FatFullRecord *rec);
u8 osStartGame(void);
void osSysInfo(void);
void osFlashInfo(void);
void osSdSpeedTest(void);
void osFlashSpeedTest(void);
void osAbout(void);
u8 osSaveSram(void);
void osCLeanGameSram(void);
u8 osLoadSram(void);
u8 osSaveRamMenu(FatFullRecord *rec);
u8 osSramToFile(FatFullRecord *rec);
u8 osFileToSram(FatFullRecord *rec);
u8 osUpdateMenu(FatFullRecord *rec);
u8 osUpdate(FatFullRecord *rec);
void osSelectGameUsb(void);
void osUpdateUsb(void);

void bi_install_os(void) ASM_ABI;


u8 cart_3e;
extern u8 os_ver;
u16 joy;
u8 bi_card_type;
u16 ram_ptr;

#define OS_RAM_SIZE 4096
u8 os_ram[OS_RAM_SIZE];
u8 flash_erase_code[128];
u8 flash_probe_code[256];
u8 spi_to_rom_code[128]; /* must match SPIROM_BUF in bios_msed.s */
u8 usb_to_rom_code[128];
RomInfo *rom_inf;

u8 osInit(void) {

    u8 resp;
    rom_inf = (RomInfo *) 0x8000;


    bi_init();
    sysInit();

    ram_ptr = OS_RAM_SIZE;

    gSetFont((u8 *) 0x8000 - 1024);

    gCleanScreen();
    gDrawStringCx("OS init...", 12);
    gRepaint();

    bi_set_ram_bank(1);
    if (rom_inf->crc != 0xaa55) {

        rom_inf->run_cfg = 0;
        rom_inf->crc = 0xaa55;
        rom_inf->file_name[0] = 0;
        osCLeanGameSram();

        gCleanScreen();
        gDrawStringCx("Settings reset to default", 10);
        gDrawStringCx("Press any key", 12);
        gRepaint();
        sysJoyWait();
        gCleanScreen();
        gSetXY(0, 0);
    }
    bi_set_rom_bank(1);

    resp = diskInit();
    if (resp)return resp;

    resp = fat_init();
    if (resp)return resp;

    return 0;
}

u8 osUsbListene2r(void) {
    return 0;
}

void osUsbListener(void) {

    u8 cmd;



    if (bi_usb_rd_busy())return;


    cmd = bi_usb_rd_byte();
    if (cmd != (u8) '+')return;

    cmd = bi_usb_rd_byte();

    switch (cmd) {

        case 't':
            bi_usb_wr_byte((u8) 'k');
            break;
        case 'g':
            osSelectGameUsb();
            osStartGame();
            break;
        case 'o':
            //usbWriteOS();
            osUpdateUsb();
            break;
        case 's':
            //FIFO_WR_BUSY;
            //FIFO_PORT = OS_VERSION;
            break;
        case 'f':
            //FIFO_WR_BUSY;
            //*fifo_port = FIRM_VERSION;
            break;
    }

}

/*
 * Favorites. A favorite is a shortcut file /FAVORITE/<game name>.fav holding
 * the absolute path of the game as its first line (see docs/favorites-spec.md).
 */
#define FAV_DIR "/FAVORITE"
#define FAV_MAX_NAME 203 /* name + ".fav" must fit the 207 characters of FatFullRecord.name */
#define FAV_NONE 0
#define FAV_ADD 1
#define FAV_REMOVE 2

typedef struct {
    u8 valid; /* 1 while the file menu was opened from a shortcut */
    u32 hdr_entry;
    u32 hdr_entry_8;
    u32 data_clsut;
} FavSrc;

static FavSrc os_fav_src;

u8 osRomMenu(FatFullRecord *rec);

static u16 fav_len(u8 *str) {

    u16 len = 0;
    while (*str++ != 0)len++;
    return len;
}

/* dst = "/FAVORITE/<name>.fav" */
static void fav_make_name(u8 *dst, u8 *name) {

    str_copy(FAV_DIR "/", dst);
    str_append(dst, name);
    str_append(dst, ".fav");
}

static void fav_message(const u8 *text) {

    const u8 *msg[3];

    msg[0] = "Favorites";
    msg[1] = text;
    msg[2] = 0;
    guiDrawMenu(msg, 0);
}

/*
 * Extracts the path from the first sector of a shortcut. buf and out may be the
 * same buffer. CR and LF in any combination end the path, trailing blanks are
 * cut. Returns 1 if out holds a valid absolute path of at most 255 characters.
 */
static u8 fav_parse_path(u8 *buf, u16 len, u8 *out) {

    u16 si = 0;
    u16 oi = 0;
    u8 c;

    if (len >= 3 && buf[0] == 0xEF && buf[1] == 0xBB && buf[2] == 0xBF)si = 3;
    while (si < len && (buf[si] == (u8) '\r' || buf[si] == (u8) '\n'))si++;

    for (; si < len; si++) {
        c = buf[si];
        if (c == (u8) '\r' || c == (u8) '\n' || c == 0)break;
        if (oi == 255)return 0;
        out[oi++] = c;
    }

    while (oi > 0 && (out[oi - 1] == (u8) ' ' || out[oi - 1] == (u8) '\t'))oi--;
    out[oi] = 0;

    if (oi < 2 || out[0] != (u8) '/')return 0;
    return 1;
}

/* Deletes the shortcut that osShortcutOpen saved in os_fav_src. */
static u8 fav_delete_src(void) {

    u8 resp;
    FatFullRecord *tmp = (FatFullRecord *) osMallocRam(sizeof (FatFullRecord));

    tmp->hdr_entry = os_fav_src.hdr_entry;
    tmp->hdr_entry_8 = os_fav_src.hdr_entry_8;
    tmp->data_clsut = os_fav_src.data_clsut;
    tmp->is_dir = 0;
    resp = fat_delete(tmp);

    osReleaseRam(sizeof (FatFullRecord));
    return resp;
}

/* FAV_NONE: the item is hidden, FAV_ADD, or FAV_REMOVE if a shortcut exists. */
static u8 fav_state(FatFullRecord *rec) {

    u8 resp;
    u8 *path;
    FatFullRecord *tmp;

    if (os_fav_src.valid)return FAV_REMOVE;
    if (!br_path_valid)return FAV_NONE;
    if (fav_len(rec->name) > FAV_MAX_NAME)return FAV_ADD;

    path = (u8 *) osMallocRam(256);
    tmp = (FatFullRecord *) osMallocRam(sizeof (FatFullRecord));
    fav_make_name(path, rec->name);
    resp = fat_open_file_by_name(path, tmp, 0);
    osReleaseRam(sizeof (FatFullRecord));
    osReleaseRam(256);

    return resp == 0 ? FAV_REMOVE : FAV_ADD;
}

static u8 fav_remove(FatFullRecord *rec) {

    u8 resp;
    u8 *path;
    FatFullRecord *tmp;

    if (os_fav_src.valid)return fav_delete_src();

    path = (u8 *) osMallocRam(256);
    tmp = (FatFullRecord *) osMallocRam(sizeof (FatFullRecord));
    fav_make_name(path, rec->name);
    resp = fat_open_file_by_name(path, tmp, 0);
    if (resp == 0)resp = fat_delete(tmp);
    osReleaseRam(sizeof (FatFullRecord));
    osReleaseRam(256);

    if (resp == FAT_ERR_NOT_EXIST || resp == FAT_ERR_PATH_NOT_EXIST)return 0;
    return resp;
}

static u8 fav_add(FatFullRecord *rec) {

    u8 resp;
    u8 *buf;
    u8 *name;
    u8 *ptr;
    u16 dir_len;
    u16 text_len;
    FatFullRecord *tmp;

    if (fav_len(rec->name) > FAV_MAX_NAME) {
        fav_message("Name too long");
        return 0;
    }

    dir_len = fav_len(br_path);
    text_len = dir_len + (dir_len == 1 ? 0 : 1) + fav_len(rec->name);
    if (text_len > 255) {
        fav_message("Path too long");
        return 0;
    }

    buf = (u8 *) osMallocRam(512);
    tmp = (FatFullRecord *) osMallocRam(sizeof (FatFullRecord));

    /* [0, 256): the text of the shortcut. [256, 512): the shortcut's own path,
     * which is cleared again before the sector is written. */
    sysMemSet(buf, 0, 512);
    ptr = buf;
    for (name = br_path; *name != 0; name++)*ptr++ = *name;
    if (dir_len != 1)*ptr++ = (u8) '/';
    for (name = rec->name; *name != 0; name++)*ptr++ = *name;
    *ptr = (u8) '\n';
    text_len++;

    name = &buf[256];
    fav_make_name(name, rec->name);

    resp = fat_open_file_by_name(name, tmp, 1);
    if (resp == FAT_ERR_PATH_NOT_EXIST) {
        resp = fat_make_dir(tmp, FAV_DIR);
        if (resp == 0)resp = fat_open_file_by_name(name, tmp, 1);
    }

    if (resp == 0) {
        sysMemSet(&buf[256], 0, 256);
        resp = fat_write_file(buf, 1);
    }
    if (resp == 0)resp = fat_set_size(tmp, text_len);

    osReleaseRam(sizeof (FatFullRecord));
    osReleaseRam(512);
    return resp;
}

/*
 * Opens a shortcut: resolves its path into rec and shows the ROM menu of the
 * game it points to.
 */
static u8 osShortcutOpen(FatFullRecord *rec) {

    u8 resp = 0;
    u8 ok = 0;
    u8 *buf;
    u16 len;
    const u8 *broken_str[] = {
        "Broken shortcut", "Remove", "Cancel", 0
    };

    os_fav_src.hdr_entry = rec->hdr_entry;
    os_fav_src.hdr_entry_8 = rec->hdr_entry_8;
    os_fav_src.data_clsut = rec->data_clsut;

    if (rec->size != 0) {

        buf = (u8 *) osMallocRam(512);

        resp = fat_open_file(rec, 0);
        if (resp == 0)resp = fat_read(buf, 1, RAM);

        if (resp == 0) {
            len = rec->size > 512 ? 512 : (u16) rec->size;
            if (fav_parse_path(buf, len, buf)) {
                resp = fat_open_file_by_name(buf, rec, 0);
                if (resp == 0 && !rec->is_dir)ok = 1;
                if (resp == FAT_ERR_NOT_EXIST || resp == FAT_ERR_PATH_NOT_EXIST)resp = 0;
            }
        }

        osReleaseRam(512);
        if (resp)return resp;
    }

    if (!ok) {
        resp = guiDrawMenu(broken_str, 0);
        if (resp == 0)return fav_delete_src();
        return 0;
    }

    os_fav_src.valid = 1;
    resp = osRomMenu(rec);
    os_fav_src.valid = 0;
    return resp;
}

u8 osRomMenu(FatFullRecord *rec) {

    u8 resp = 0;
    u8 fav;
    const u8 *rom_menu_str[6];

    rom_menu_str[0] = "File Menu";
    rom_menu_str[1] = "Load And Start";
    rom_menu_str[2] = "Load Only";
    rom_menu_str[3] = "Hex View";
    rom_menu_str[4] = 0;
    rom_menu_str[5] = 0;

    /* Looks up the shortcut (this reloads fat_dir, which the browser rebuilds
     * after the file menu), so do it before anything else is drawn. */
    fav = fav_state(rec);
    if (fav == FAV_ADD) {
        rom_menu_str[4] = "Add to favorites";
    } else if (fav == FAV_REMOVE) {
        rom_menu_str[4] = "Remove from favorites";
    }

    resp = guiDrawMenu(rom_menu_str, 0);

    if (resp == 0) {
        resp = osSelectGame(rec);
        if (resp)return resp;
        resp = osStartGame();
        if (resp)return resp;
    } else if (resp == 1) {
        resp = osSelectGame(rec);
        return resp;
    } else if (resp == 2) {
        resp = guiHexView(rec);
        return resp;
    } else if (resp == 3 && fav == FAV_ADD) {
        return fav_add(rec);
    } else if (resp == 3 && fav == FAV_REMOVE) {
        return fav_remove(rec);
    }


    return 0;
}

u8 osFileMenu(FatFullRecord *rec) {

    u8 resp = 0;
    const u8 * zip_list[] = {"zip", "rar", "7z", "7z ", 0};
    const u8 * zip_menu_str[] = {
        "File Menu", "ROM file must be unzipped", 0
    };


    os_fav_src.valid = 0;

    if (str_extension(".mso", rec->name)) {
        return osUpdateMenu(rec);
    } else if (str_extension(".fav", rec->name)) {
        return osShortcutOpen(rec);
    } else if (str_extension(".txt", rec->name)) {
        return guiHexView(rec);
    } else if (str_extension_list(zip_list, rec->name)) {
        guiDrawMenu(zip_menu_str, 0);
        return 0;
    } else if (str_extension(".srm", rec->name)) {
        resp = osSaveRamMenu(rec);
    } else {
        resp = osRomMenu(rec);
    }
    return resp;
}

void *osMallocRam(u16 size) {

    if (ram_ptr < size) {
        guiPrintError(ERR_OUT_OF_RAM1);
        for (;;)osUsbListener();
    }

    ram_ptr -= size;
    return (void *) &os_ram[ram_ptr];
}

void osReleaseRam(u16 size) {

    ram_ptr += size;
    if (ram_ptr > OS_RAM_SIZE) {
        guiPrintError(ERR_OUT_OF_RAM2);
        for (;;)osUsbListener();
    }
}

void g_set_vdp_reg(u8 reg, u8 val) ASM_ABI;

u8 osMainMenu(void) {

    u8 selector;
    const u8 * menu_str[] = {
        "Main Menu", "Start Game", "Device Info", "SD Read Speed", "Flash Write Speed", "About", 0
    };


    selector = 0;
    for (;;) {
        gCleanScreen();
        selector = guiDrawMenu(menu_str, selector);
        if (selector == 0)osStartGame();
        if (selector == 1)osSysInfo();
        if (selector == 2)osSdSpeedTest();
        if (selector == 3)osFlashSpeedTest();
        if (selector == 4)osAbout();
        if (selector == 0xff)break;
    }


    return 0;
}

u8 osExitBrowser(void) {
    osMainMenu();
    return 0;
}

u16 osGetDate(void) {
    return 0;
}

u16 osGetTime(void) {
    return 0;
}

void osSysInfo(void) {

    u8 x = 6;
    u8 y = 7;
    u8 *inf_ptr = (u8 *) 0xbf10;

    gCleanScreen();

    gSetPal(0);

    gDrawString("CPLD Version:", x, y);
    gAppendNum(bi_get_cpld_ver());
    y += 2;

    gDrawString("OS Version:  ", x, y);
    gAppendNum(os_ver);
    y += 2;

    gDrawString("Max Dir Size:", x, y);
    gAppendNum(OS_MAX_DIR_SIZE);
    y += 2;

    gDrawString("Cart Type:   ", x, y);
    if (bi_is_gg_cart()) {
        gAppendString("GG");
    } else {
        gAppendString("SMS");
    }
    y += 2;

    bi_set_rom_bank(0);
    *(u8 *) 0xffff = 3;
    gDrawString("Asm date: ", x, y);
    gAppendString(inf_ptr);
    y += 2;
    bi_set_rom_bank(1);

    gRepaint();
    sysJoyWait();

    osFlashInfo();
}

/* Prints the flash chip ids and the CFI timing fields (second info page). */
static void osFlashHexRow(u8 *src, u8 y) {

    u8 i;
    gDrawString("", 1, y);
    for (i = 0; i < 8; i++) {
        gAppendHex8(src[i]);
        gAppendChar((u8) ' ');
    }
}

void osFlashInfo(void) {

    u8 *buf = (u8 *) osMallocRam(224);
    u8 *cfi = 0;
    u8 stride = 0;
    u8 r;
    u8 y = 14;

    bi_set_rom_bank(1);
    bi_flash_probe(buf);
    bi_set_rom_bank(1);

    /* the chip answers to one of the two cfi entry addresses; the table is
     * either packed (x8, "QRY" at 0x10) or on even bytes (byte mode, 0x20) */
    for (r = 0; r < 2 && cfi == 0; r++) {
        u8 *b = buf + 16 + r * 96;
        if (b[0x10] == 'Q' && b[0x11] == 'R' && b[0x12] == 'Y') {
            cfi = b;
            stride = 1;
        } else if (b[0x20] == 'Q' && b[0x22] == 'R' && b[0x24] == 'Y') {
            cfi = b;
            stride = 2;
        }
    }

    gCleanScreen();
    gSetPal(0);
    gDrawString("Flash probe", 1, 1);
    gDrawString("ID 0-7 (aaa/555):", 1, 3);
    osFlashHexRow(buf, 4);
    gDrawString("ID 0-7 (5555/2aaa):", 1, 5);
    osFlashHexRow(buf + 208, 6);
    gDrawString("CFI 10-17 (entry aa):", 1, 8);
    osFlashHexRow(buf + 16 + 0x10, 9);
    gDrawString("CFI 20-27 (entry aa):", 1, 11);
    osFlashHexRow(buf + 16 + 0x20, 12);

    if (cfi == 0) {
        gDrawString("CFI: not found", 1, y);
    } else {
        gDrawString("CFI: ", 1, y);
        gAppendString(stride == 1 ? "x8" : "byte mode");
        y += 2;
        gDrawString("Prog us:   ", 1, y);
        gAppendNum((u32) 1 << cfi[0x1f * stride]);
        y += 2;
        gDrawString("Buf us:    ", 1, y);
        r = cfi[0x20 * stride];
        if (r == 0) {
            gAppendString("none");/* 0 = write buffer not supported */
        } else {
            gAppendNum((u32) 1 << r);
        }
        y += 2;
        gDrawString("Erase ms:  ", 1, y);
        gAppendNum((u32) 1 << cfi[0x21 * stride]);
        y += 2;
        gDrawString("Buf bytes: ", 1, y);
        r = cfi[0x2a * stride];
        if (r == 0) {
            gAppendString("none");
        } else {
            gAppendNum((u32) 1 << r);
        }
    }

    osReleaseRam(224);
    gRepaint();
    sysJoyWait();
}

/*
 * Speed tests. The only clock is the VDP frame flag (bit 7 of the status port),
 * which stays set until it is read. It is polled once after every slice of one
 * sector, and a slice is shorter than a frame, so the polls count frames. The
 * video standard is unknown, so results are shown for 60 Hz and 50 Hz.
 */
static u16 speed_frames;

static void osSpeedTick(void) {
    if (sysVdpStatus() & 0x80)speed_frames++;
}

static void osSpeedStart(void) {
    sysVdpStatus(); /* clear a stale flag */
    speed_frames = 0;
}

/* prints 4 rows from y: label, frames, KB/s and (flash only) us/byte */
static u8 osSpeedResult(u8 *label, u16 sectors, u16 frames, u8 y, u8 us) {

    u32 kb = sectors / 2;

    gDrawString(label, 1, y++);
    gDrawString("frames: ", 1, y++);
    gAppendNum(frames);
    if (frames == 0) {
        gDrawString("too fast to measure", 1, y++);
        return y;
    }
    gDrawString("KB/s: ", 1, y++);
    gAppendNum(kb * 60 / frames);
    gAppendString(" (60Hz) ");
    gAppendNum(kb * 50 / frames);
    gAppendString(" (50Hz)");
    if (us) {
        gDrawString("us/byte: ", 1, y++);
        gAppendNum((u32) frames * 16667UL / ((u32) sectors * 512));
        gAppendString(" (60Hz) ");
        gAppendNum((u32) frames * 20000UL / ((u32) sectors * 512));
        gAppendString(" (50Hz)");
    }
    return y;
}

#define SPEED_SEQ_SECTORS 512
#define SPEED_RND_SECTORS 128

void osSdSpeedTest(void) {

    u8 *buf;
    u8 resp = 0;
    u16 i;
    u16 f_seq = 0;
    u16 f_rnd = 0;
    u8 y;

    gCleanScreen();
    gSetPal(0);
    gDrawString("SD read speed test", 1, 1);
    gDrawString("Reading...", 1, 3);
    gRepaint();

    buf = (u8 *) osMallocRam(512);

    /* one stream: every call continues the previous multi block read */
    diskCloseRW();
    osSpeedStart();
    for (i = 0; i < SPEED_SEQ_SECTORS && resp == 0; i++) {
        resp = diskReadToRam(i, buf, 1);
        osSpeedTick();
    }
    f_seq = speed_frames;

    /* every call skips a sector, so each one closes and reopens the stream */
    if (resp == 0) {
        diskCloseRW();
        osSpeedStart();
        for (i = 0; i < SPEED_RND_SECTORS && resp == 0; i++) {
            resp = diskReadToRam(i * 2, buf, 1);
            osSpeedTick();
        }
        f_rnd = speed_frames;
    }
    diskCloseRW();
    osReleaseRam(512);

    gCleanScreen();
    gSetPal(0);
    gDrawString("SD read speed test", 1, 1);
    if (resp) {
        guiPrintError(resp);
    } else {
        y = osSpeedResult("Sequential 256KB", SPEED_SEQ_SECTORS, f_seq, 3, 0);
        y = osSpeedResult("Single sectors 64KB", SPEED_RND_SECTORS, f_rnd, y + 1, 0);
    }
    gRepaint();
    sysJoyWait();
}

/*
 * Erases the 64 KB block at flash 0x10000 (the staging block osUpdate uses)
 * and fills it with the first 128 sectors of the card through the normal
 * SD -> flash path. This destroys the loaded game if it is larger than 64 KB.
 */
void osFlashSpeedTest(void) {

    u8 resp;
    u16 i;
    u16 addr;
    u8 y;
    const u8 * menu_str[] = {
        "Flash Write Test", "Cancel", "Erase 64K, loaded game is lost", 0
    };

    gCleanScreen();
    resp = guiDrawMenu(menu_str, 0);
    if (resp != 1)return;

    gCleanScreen();
    gSetPal(0);
    gDrawString("Flash write speed test", 1, 1);
    gDrawString("Erase...", 1, 3);
    gRepaint();
    bi_flash_erase(0x10000, 1);

    gDrawString("Write...", 1, 5);
    gRepaint();

    diskCloseRW();
    addr = 128; /* sector 128 = flash 0x10000 */
    resp = 0;
    osSpeedStart();
    for (i = 0; i < 128 && resp == 0; i++) {
        resp = diskReadToRom(i, &addr, 1);
        addr++;
        osSpeedTick();
    }
    diskCloseRW();
    bi_set_rom_bank(1);

    gCleanScreen();
    gSetPal(0);
    gDrawString("Flash write speed test", 1, 1);
    if (resp) {
        guiPrintError(resp);
    } else {
        y = osSpeedResult("Write 64KB (erase excluded)", 128, speed_frames, 3, 1);
    }
    gRepaint();
    sysJoyWait();
}

void osAbout(void) {

    u8 gg_cart = bi_is_gg_cart();

    gCleanScreen();
    gSetXY(0, 2);
    gSetPal(4);
    gConsPrint("");
    if (gg_cart) {
        gConsPrint("EverDrive GG ");
        gConsPrint("Developed by:");
        gSetPal(0);
        gConsPrint("I. Golubovskiy");
    } else {
        gConsPrint("Master EverDrive Flash Cart");
        gConsPrint("Developed by I. Golubovskiy");
    }


    gSetPal(4);
    gConsPrint("");

    gConsPrint("Support:");
    gSetPal(0);
    gConsPrint("biokrik@gmail.com");
    gConsPrint("http://krikzz.com");

    gConsPrint("");
    gSetPal(4);
    gConsPrint("Control:");
    gSetPal(0);
    if (gg_cart) {
        gConsPrint("LEF/RIG-switch page");
    } else {
        gConsPrint("LEFT/RIGHT-switch page");
    }
    gConsPrint("1-file menu");
    gConsPrint("2-back");
    gConsPrint("2 in root-main menu");


    gDrawString("SN:IrataHack", 2, 23);

    gRepaint();

    sysJoyWait();
}

/*
CFG_ROM_REGS_ON = 1
CFG_SPI_SS = 2
CFG_SPI_FULL_SPEED = 4
CFG_CDM_MAP = 8
CFG_AUTO_BUSY = 16
CFG_ROM_WE_OFF = 32
CFG_SMS_MODE = 64*/

#define REG_CFG *((u8 *)0xfff8)

u8 osStartGame(void) {

    u8 cfg;
    g_set_vdp_reg(1, 0);

    if ((rom_inf->run_cfg & CFG_SMS_MODE)) {
        REG_CFG |= CFG_SMS_MODE;
    }

    if (bi_is_gg_cart()) {
        gSetSGpal();
    }



    bi_set_ram_bank(1);
    cfg = CFG_ROM_WE_OFF | rom_inf->run_cfg;
    bi_set_rom_bank(1);



    bi_start_game(cfg);
    return 0;
}

void osSetRomCfg(u8 *name) {

    volatile u8 norm_size;
    volatile u8 codemasters = 1;
    volatile u8 *rom_ptr = (u8*) 0xbfe9;
    u8 i;
    u8 run_cfg;

    run_cfg = 0;

    *(u8 *) 0xffff = 1;
    bi_set_rom_bank(1);
    norm_size = *((u8 *) 0xbfff);
    norm_size &= 0xf;



    if (norm_size == 0x0c)norm_size = 2;
    else
        if (norm_size == 0x0e)norm_size = 4;
    else
        if (norm_size == 0x0f)norm_size = 8;
    else
        if (norm_size == 0x00)norm_size = 16;
    else
        if (norm_size == 0x01)norm_size = 32;
    else
        norm_size = 64;

    if (norm_size != *((u8 *) 0xbfe0) && norm_size != 2)codemasters = 0;

    if (*rom_ptr++ == 0)codemasters = 0;
    for (i = 0; i < 6; i++) {
        if (*rom_ptr++ != 0)codemasters = 0;
    }

    if (*((u8 *) 0xbfe0) < 8 || *((u8 *) 0xbfe0) > 32)codemasters = 0;


    if (str_extension(".gg", name) == 0) {
        run_cfg |= CFG_SMS_MODE;
    }


    if (codemasters) {
        run_cfg |= CFG_CDM_MAP;
    }

    bi_set_ram_bank(1);
    rom_inf->run_cfg = run_cfg;
    bi_set_rom_bank(1);

    /*
    if ((run_cfg & CFG_CDM_MAP)) {
        gConsPrint("CDM MAPPER");
    }

    if ((run_cfg & CFG_SMS_MODE)) {
        gConsPrint("SMS MODE");
    } else {
        gConsPrint("GG MODE");
    }*/

}

u8 osSelectGame(FatFullRecord *rec) {

    u8 resp;
    u16 addr;
    u8 slen;
    u8 err_len;

    if (rec->size > 0x100000)return ERR_ROM_SIZE;

    gCleanScreen();
    gSetXY(1, 1);
    gSetPal(0);
    gConsPrint("");
    gConsPrint("");
    if (bi_is_gg_cart()) {
        gConsPrint("!!DO NOT TURN OFF!!");
        gSetPal(0);
        gConsPrint("-------------------");
    } else {
        gConsPrint("!DO NOT TURN OFF THE SYSTEM!");
        gSetPal(0);
        gConsPrint("----------------------------");
    }
    gRepaint();



    resp = osSaveSram();
    if (resp)return resp;

    resp = fat_open_file(rec, 0);
    if (resp)return resp;

    if ((file.sec_available & 1) != 0) {
        resp = fat_skip_sectors(1);
        if (resp)return resp;
    }

    if (file.sec_available == 0)return ERR_ROM_SIZE; /* len 0 would erase 256 blocks */

    err_len = file.sec_available / 128;
    if ((file.sec_available & 127) != 0)err_len++;

    gConsPrint("Erase...");
    gRepaint();
    bi_flash_erase(0, err_len);

    gConsPrint("Write.");
    gRepaint();
    addr = 0;
    while (file.sec_available) {
        slen = file.sec_available > 128 ? 128 : file.sec_available;
        resp = fat_read((u8*) & addr, slen, ROM);
        if (resp)return resp;
        gAppendChar((u8) '.');
        gRepaint();
    }

    bi_set_ram_bank(1);
    str_copy(rec->name, rom_inf->file_name);
    bi_set_rom_bank(1);
    resp = osLoadSram();
    if (resp)return resp;

    osSetRomCfg(rec->name);



    //gConsPrint("ok");
    gRepaint();


    return 0;
}

u8 _osSaveSram(FatFullRecord *rec) {

    u16 resp;
    u16 i;
    u8 *sram_ptr = (u8 *) 0x8000;

    bi_set_ram_bank(1);
    if (rom_inf->file_name[0] == 0)return 0;

    bi_set_ram_bank(0);
    for (i = 0; i < OS_SAVE_FILE_SIZE; i++) {
        if (*sram_ptr++ != OS_EMPTY_RAM_BYTE)break;
    }
    sram_ptr = (u8 *) 0x8000;

    if (i == OS_SAVE_FILE_SIZE)return 0;

    gConsPrint("Backup save RAM...");
    gRepaint();

    bi_set_ram_bank(1);
    fat_make_sync_name(SAVE_DIR, rom_inf->file_name, "srm", rom_inf->sync_name);


    resp = fat_open_file_by_name(rom_inf->sync_name, rec, OS_SAVE_FILE_SIZE / 512);

    if (resp == FAT_ERR_PATH_NOT_EXIST) {
        resp = fat_make_dir(rec, SAVE_DIR);
        if (resp)return resp;
        resp = fat_open_file_by_name(rom_inf->sync_name, rec, OS_SAVE_FILE_SIZE / 512);
    }
    if (resp)return resp;


    bi_set_ram_bank(0);
    resp = fat_write_file(sram_ptr, OS_SAVE_FILE_SIZE / 512);
    if (resp)return resp;


    return 0;
}

u8 osSaveSram(void) {

    u8 resp;
    FatFullRecord *rec = (FatFullRecord *) osMallocRam(sizeof (FatFullRecord));
    resp = _osSaveSram(rec);
    osReleaseRam(sizeof (FatFullRecord));
    bi_set_rom_bank(1);

    return resp;
}

u8 _osLoadSram(FatFullRecord *rec) {

    u16 resp;
    u32 size;

    osCLeanGameSram();


    bi_set_ram_bank(1);
    fat_make_sync_name(SAVE_DIR, rom_inf->file_name, "srm", rom_inf->sync_name);


    resp = fat_open_file_by_name(rom_inf->sync_name, rec, 0);
    if (resp == FAT_ERR_NOT_EXIST)return 0;
    if (resp)return resp;

    gConsPrint("Load save RAM...");
    gRepaint();

    size = OS_SAVE_FILE_SIZE / 512;
    if (size > file.sec_available)size = file.sec_available;

    bi_set_ram_bank(0);
    resp = fat_read((void *) 0x8000, size, RAM);
    if (resp)return resp;

    return 0;
}

u8 osLoadSram(void) {

    u8 resp;
    FatFullRecord *rec = (FatFullRecord *) osMallocRam(sizeof (FatFullRecord));
    resp = _osLoadSram(rec);
    osReleaseRam(sizeof (FatFullRecord));
    bi_set_rom_bank(1);
    return resp;
}

void osCLeanGameSram(void) {

    u16 i;
    u8 *sram_ptr = (u8 *) 0x8000;

    bi_set_ram_bank(0);
    for (i = 0; i < OS_SAVE_FILE_SIZE; i++)*sram_ptr++ = OS_EMPTY_RAM_BYTE;
    bi_set_rom_bank(1);
}

u8 osSaveRamMenu(FatFullRecord *rec) {

    u8 resp;
    const u8 * sram_menu_str[] = {
        "File Menu", "Cancel", "Copy File To SRAM", "Copy SRAM To File", "Hex View", 0
    };
    resp = guiDrawMenu(sram_menu_str, 0);

    if (resp == 0) {
        return 0;
    } else if (resp == 1) {
        resp = osFileToSram(rec);
        return resp;
    } else if (resp == 2) {
        resp = osSramToFile(rec);
        return resp;
    } else if (resp == 3) {
        resp = guiHexView(rec);
        return resp;
    }
    return 0;
}

u8 osFileToSram(FatFullRecord *rec) {

    u16 resp;
    u16 len;

    resp = fat_open_file(rec, 0);
    if (resp)return resp;

    len = rec->size / 512;
    if (rec->size % 512 != 0)len++;
    if (len > OS_SAVE_FILE_SIZE / 512)len = OS_SAVE_FILE_SIZE / 512;

    bi_set_ram_bank(0);
    resp = fat_read((u8 *) 0x8000, len, RAM);
    bi_set_rom_bank(1);
    if (resp)return resp;

    return 0;
}

u8 osSramToFile(FatFullRecord *rec) {

    u16 resp;
    u16 len;


    if (rec->size < OS_SAVE_FILE_SIZE) {
        len = rec->size / 512;
        if (rec->size % 512 != 0)len++;
    } else {
        len = OS_SAVE_FILE_SIZE / 512;
    }

    resp = fat_open_file(rec, len);
    if (resp)return resp;

    bi_set_ram_bank(0);
    resp = fat_write_file((u8 *) 0x8000, len);
    bi_set_rom_bank(1);
    if (resp)return resp;

    return 0;
}

u8 osUpdateMenu(FatFullRecord *rec) {

    u8 resp;
    const u8 * menu_str[] = {
        "File Menu", "Cancel", "Update OS", 0
    };
    resp = guiDrawMenu(menu_str, 0);

    if (resp == 1)return osUpdate(rec);

    return 0;
}

u8 osUpdate(FatFullRecord *rec) {

    u8 resp;
    u16 addr;
    u8 *buff;
    u8 edos;

    gCleanScreen();
    gSetPal(0);
    gDrawStringCx("!DO NOT TURN OFF THE SYSTEM!", 11);
    gRepaint();

    if (rec->size != 0x8000)return ERR_OS_SIZE;

    resp = fat_open_file(rec, 0);
    if (resp)return resp;

    buff = osMallocRam(512);
    resp = fat_read(buff, 1, RAM);
    edos = str_cmp_len(&buff[0x80], "EDOS", 4);
    osReleaseRam(512);
    if (resp)return resp;
    if (!edos)return ERR_OS_FILE;

    resp = fat_open_file(rec, 0);
    if (resp)return resp;

    bi_flash_erase(0x10000, 1);

    addr = 128;
    resp = fat_read((u8*) & addr, 64, ROM);
    if (resp)return resp;

    bi_install_os();


    return 0;
}

void osSelectGameUsb(void) {

    u8 wr_len;
    u16 addr;

    gSetPal(0);
    gCleanScreen();
    gSetXY(0, 2);
    gConsPrint("USB loading...");
    gRepaint();
    wr_len = bi_usb_rd_byte();
    if (wr_len > 16 || wr_len == 0)return;

    //osSaveSram();


    gConsPrint("Flash Erase...");
    gRepaint();

    bi_flash_erase(0, wr_len);
    bi_usb_wr_byte((u8) 'k');

    gConsPrint("Copy ROM.");
    gRepaint();

    addr = 0;
    while (wr_len) {

        bi_usb_to_rom(&addr, 64);
        bi_usb_wr_byte((u8) 'k');
        addr += 64;
        bi_usb_to_rom(&addr, 64);
        bi_usb_wr_byte((u8) 'k');
        addr += 64;

        wr_len--;
        gAppendChar((u8) '.');
        gRepaint();
    }

    bi_set_ram_bank(1);
    str_copy("usb-game-savedata.sms", rom_inf->file_name);
    rom_inf->run_cfg = 0;
    bi_set_rom_bank(1);
    osLoadSram();


    /*
        vdpDrawConsStr("game upload", PAL1);
        vdp_repaint();
        FIFO_RD_BUSY;
        r_write_len = FIFO_PORT;
        if (r_write_len > 16) {
            FIFO_WR_BUSY;
            FIFO_PORT = 'e';
        }
        vdpDrawConsStr("erase...", PAL1);
        vdp_repaint();
        eprErase(0x100000, r_write_len);
        FIFO_WR_BUSY;
        FIFO_PORT = 'k';
        vdpDrawConsStr("write...", PAL1);
        vdp_repaint();
        r_usb_game_load();
        startGame();*/
}

void osUpdateUsb(void) {

    u16 addr;
    gSetPal(0);
    gCleanScreen();
    gSetXY(0, 2);
    gConsPrint("USB loading...");
    gRepaint();


    bi_flash_erase(0x10000, 1);
    bi_usb_wr_byte((u8) 'k');
    addr = 128;
    bi_usb_to_rom(&addr, 64);
    bi_usb_wr_byte((u8) 'k');
    bi_install_os();
}

#endif
