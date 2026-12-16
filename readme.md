SMS Everdrive source
====================

This repo contains a mirror of sources released for Everdrive. Each commit is one version. Most versions do not have source!

The code in `src/` is the menu and file-browser OS that runs on the Master Everdrive cartridge itself (SD card browsing, game loading, save handling). It has been stripped down to the Sega Master System / Game Gear parts.

Building
--------

You need the [SDCC](https://sdcc.sourceforge.net/) Z80 compiler. SDCC 4.6.0 is what the Makefile expects, and it must be unpacked in `src/sdcc-4.6.0/` (about 275 MB, not tracked by git, so do not `git add` it). If SDCC is somewhere else, change `HOME_Z80` at the top of `src/Makefile`, or pass it on the command line (`make HOME_Z80=<sdcc>/bin`).

    cd src
    make

This produces `src/iratahack.mso`, a 32 KB image (the program with the 1 KB `font_sms.bin` embedded). To install a build on a cartridge, copy it to the SD card (any name ending in `.mso` works). The browser only offers "Update OS" for files with the `.mso` extension. Then open the file in the browser and choose "Update OS" (see the warning below).

Remove the build products with `make clean`. This deletes all build outputs in `src/` (`*.rel`, `*.sym`, `*.asm`, `*.lst`, `*.o`, `*.ihx`, `*.smx`, `*.mso`, `*.lk`, `*.noi`, `*.map`), so copy any listing you want to keep first. There are no tests.

Notes:

- **Other SDCC versions.** Only SDCC 4.6.0 is tested with the current Makefile (it uses `.incbin` for the font). Earlier versions (4.2.0, 3.3) built the older Makefile; for 3.3 you would also need `CFLAGS="-mz80"` and an assembler that supports `.incbin`.
- **Compiler flags matter.** They change the code for the whole OS. After changing them, launch a real game from a card with 512-byte clusters before trusting the build.
- **Do not flash an unproven build.** "Update OS" copies the new OS over the old one without verifying it. A broken build can leave the cartridge unusable. Run a new build in an emulator first, and know how to revert (next item).
- **Reverting to the original firmware.** Hold **A + B + Right** to revert the cartridge to the original firmware. Use this if a build of this OS does not work.

Using it
--------

The SD card must be FAT32 (FAT16 is rejected). Games must be unzipped `.sms` / `.gg` ROM files.

### The browser

The browser lists the files and folders of the SD card, in directory order. Up/Down moves the cursor and Left/Right switches page.

| Button | Action |
|---|---|
| 1 | Open the folder, or open the file menu of the file under the cursor |
| 2 | Go back to the parent folder. In the root folder it opens the main menu |
| Start | Start the game that is currently loaded |

Names ending in `.fav` are shown without the `.fav`.

### File menus

The menu depends on the type of the selected file.

**ROM files (the default)**

| Item | What it does |
|---|---|
| Load And Start | Writes the ROM to the cartridge flash and starts it. The save RAM of the previously loaded game is saved to the card first |
| Load Only | Writes the ROM to flash without starting it. Press Start in the browser to run it |
| Hex View | Shows the contents of the file |
| Add to favorites / Remove from favorites | Creates or removes a shortcut to this game (see "Favorites" below) |

**Save files (`.srm`)**

| Item | What it does |
|---|---|
| Cancel | Closes the menu |
| Copy File To SRAM | Loads the file into the cartridge save RAM |
| Copy SRAM To File | Writes the cartridge save RAM into the file |
| Hex View | Shows the contents of the file |

**OS update files (`.mso`)**

| Item | What it does |
|---|---|
| Cancel | Closes the menu |
| Update OS | Installs a new OS. The file must have the `.mso` extension (a build produces `iratahack.mso`), be exactly 32 KB and contain the `EDOS` marker. **Do not turn the system off while it runs, and see the warning under "Building"** |

**Other files**

- `.txt` files open directly in the hex view.
- `.zip`, `.rar` and `.7z` files show the message "ROM file must be unzipped".
- `.fav` files are favorites shortcuts (see below).

### Main menu

Open it with button 2 in the root folder.

| Item | What it does |
|---|---|
| Start Game | Starts the currently loaded game |
| Device Info | First page: CPLD version, OS version, maximum directory size (the number of entries a folder listing can hold, see "Memory Usage"), cartridge type (SMS or GG) and the build date. Press a button for a second page that identifies the flash chip and shows its timing values |
| SD Read Speed | Reads 256 KB sequentially and 64 KB in single sectors, and shows the speeds |
| Flash Write Speed | Asks for confirmation, then erases the 64 KB flash block at `0x10000` and writes the first 128 sectors from the card into it, and shows the speed. It destroys a loaded game that is larger than 64 KB |
| Memory Usage | RAM use: the size of the static data, how much of the allocation pool is in use, the directory capacity (entries), and the stack high-water mark since reset against the stack reserve (`STACK_SIZE` in `src/bios_msed.s`). Useful after trying the deepest menus, to see how close the stack came to its limit |
| About | Version and credits, and the controls |

### Saves

Games that use save RAM are backed up to `/SAVE/<game name>.srm` on the SD card, and restored when the game is loaded again. The `/SAVE` folder is created automatically.

### Favorites

A favorite is a small shortcut file in the `/FAVORITE` folder on the card (the folder is created the first time you add one). It contains the full path of the game as text, for example `/GAMES/SMS/Sonic The Hedgehog.sms`, and is named `<game file name>.fav`.

- **Add to favorites** (in the file menu of a ROM) creates the shortcut.
- Open the `FAVORITE` folder like any other folder. Opening a shortcut shows the same file menu as the original game, so you can load and start it from there. The save file is the same as for the original.
- **Remove from favorites** deletes the shortcut (not the game). It is available from the game's own file menu and from the shortcut's menu.
- A shortcut whose game was moved, renamed or deleted shows "Broken shortcut", with the choices Remove and Cancel.
- You can also create shortcuts by hand on a PC: make a text file ending in `.fav` in the `FAVORITE` folder whose first line is the absolute path of the game. Line endings (LF or CRLF) and trailing spaces do not matter.
- Limits: a game file name of up to 203 characters, a path of up to 255 characters. Favorites are not offered inside folders deeper than that.

See `docs/favorites-spec.md` for the design.
