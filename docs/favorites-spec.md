# Spec: Favorite games, shortcut files (implemented)

Replaces two earlier designs: a `favorites.fav` text list, and copying the ROM.

## Goal
From the file menu the user can mark a game as a favorite. This creates a tiny
**shortcut file** in the `/FAVORITE` folder in the root of the SD card. A
shortcut is a text file containing the path of the original game. The user can
also create shortcuts by hand on a PC. `/FAVORITE` is opened like any folder,
and opening a shortcut behaves as if the original game had been opened. No ROM
is copied. Directory listings are not changed in any way (no colour, no marker).

## Constraints from the current code (checked)
- **No symbolic links** exist in FAT32 or in this browser. The shortcuts are our own file type, recognised by the `.fav` extension.
- **The browser does not track a path.** It keeps only `current_dir` (a cluster) and `sel_stack[]`. Adding a favorite needs the original's full path, so the browser must track one (see "Current path").
- **`fat_seek_record` (and so `fat_open_file_by_name`) reloads directories** with `fat_load_dir`. That overwrites `fat_dir` and `fat_dir_size`, which hold the current listing. This is safe from the file menu, because the browser reloads the listing after `osFileMenu` (`full_repaint = 2`). **Keep that invariant.**
- **No delete function exists.** `fat_delete` must be written.
- **Short-name collision bug.** `fat_make_record` builds the 8.3 name as the first 4 characters + `~` + `idx`, with `idx = fat_dir_size` of whichever directory is loaded, not the target one. Two names in `/FAVORITE` with the same first 4 characters can get the same short name. This must be fixed first. The same bug can already affect `/SAVE` today.
- **The shared `File file` is global**, and a file is either open for read or for write.
- `fat_make_record` allocates the clusters but does **not** clean them for a file. Write the whole 512-byte sector, zero-padded.
- **RAM:** the Z80 has 8 KB at `0xC000-0xDFFF`. Since this spec was written, the fixed 4 KB `os_ram[]` array was replaced: the `osMallocRam` pool now runs from the end of the static data (`bi_ram_end()`) up to a stack reserve of `STACK_SIZE` (512) bytes below the stack top `0xDFF0`. See "RAM map" in `CLAUDE.md`.
  - **Current numbers (26,336-byte build):** static data is 2,882 bytes (ending at `0xCB42`), the pool is 4,782 bytes, and the stack reserve is 512 bytes. `fat_dat` 512 + `fat_tab` 512 + `fat_dir` (`fat_dir_max` x 4 = 2,732 bytes) are permanent, and `OS_RAM_RESERVE` (1,024 bytes) is kept for temporary buffers.
  - This design needs one transient 512-byte buffer and one `FatFullRecord` (741 bytes together) from the pool, which fits the 1,024-byte reserve but not alongside anything else large. Do not allocate both while `guiDrawBrowser`'s record is held.
  - Static additions: `br_path[256]` and `os_fav_src` (13 bytes), about 270 bytes.
  - **Measured stack depth:** the deepest use seen so far is 212 bytes (main menu > Memory Usage shows it). Not every path has been exercised.
- Joypad buttons are all taken, so everything goes through the file menu.

## Shortcut file
- Location: `/FAVORITE/<anything>.fav`. Files created by the OS are named `<original file name>.fav`, for example `/FAVORITE/Sonic The Hedgehog.sms.fav`. The OS never relies on that name when reading, so PC-made shortcuts can be named freely.
- **Content:** plain text. The first non-blank line is the **absolute path** of the game, `/` separated, for example `/GAMES/SMS/Sonic The Hedgehog.sms`.
  - A UTF-8 BOM is skipped. Everything after the first path line is ignored (the user may add comments).
  - **Line ends and stripping:** `\r` (CR) and `\n` (LF) both end the path, in any combination (`\n`, `\r\n`, a lone `\r`, `\n\r`, `\r\r\n`). Parsing: skip any leading CR and LF characters (blank lines), copy characters up to the first CR, LF or `0x00`, and that is the path. The stored path therefore never contains a CR or LF, and `fat_open_file_by_name` never sees one. Also strip trailing spaces and tabs from the path, since editors often leave them. Do this in one helper (`fav_parse_path`) that the resolver calls.
  - The OS itself always writes the path followed by a single `\n`.
  - End of data: the first `0x00` byte, or the file size (`rec->size`), whichever comes first. Only the first sector is read, so the path must be within the first 511 bytes, and at most 255 characters.
  - The path must start with `/`. Matching is case-insensitive, as FAT is.
- Files written by the OS contain `path\n` and then zeros. After writing, the OS sets the directory entry's byte size to the real text length (the clusters stay allocated). That way a PC text editor shows clean text instead of padding. This is the same entry edit that `fat_resize_file` already does, with a smaller value.
- Max shortcut file name: 207 characters, because `fat_get_full_record` terminates names at index 208 (`rec_name[208] = 0`). That limits an OS-created `<name>.fav` to a 203-character original name. Longer: "Name too long".

**Resolving a shortcut** (when the user opens it):
1. Read the first sector and parse the path as above.
2. `fat_open_file_by_name(path, rec, 0)` (no creation). Fail if it is a directory.
3. If the path is missing, empty, a directory, or not found (`FAT_ERR_NOT_EXIST`, `FAT_ERR_PATH_NOT_EXIST`), the link is **broken**. Show a small menu, **"Broken shortcut"**, with "Remove" and "Cancel".

A moved or renamed original therefore breaks the link, and a replaced file with the same path simply launches. Both are intended: it is the same as the user typing the path.

## Current path (browser change)
- Add `static u8 br_path[256]`. It holds the current directory path, `"/"` at the root.
- On entering a directory (the `br_rec.is_dir` branch), append `/name` using `br_rec.name` (`fat_make_path_name` handles the root case). On `A` (back), cut at the last `/`.
- If a path would exceed 255 bytes, set `br_path_valid = 0`. Navigation continues, but favorites are disabled below that point, and the menu item is hidden. Never block navigation.
- There is no second path buffer. Add builds `br_path` + `/` + `rec->name` directly in its 512-byte sector buffer (see Add), so the only static path is `br_path`. It is used only when `br_path_valid` is set.

## Required FAT changes

### A. Unique short names (`fat_make_record`)
- Take the starting `idx` from a hash of the full name (not `fat_dir_size`).
- Before writing, scan the target directory's short-name fields. If the generated 11-byte name already exists, increase `idx` and try again.
- This also fixes the same latent bug for `/SAVE` and `fat_make_dir`.

### B. `u8 fat_delete(FatFullRecord *rec)`
1. **Directory entries:** mark every entry from `rec->hdr_entry` to `rec->hdr_entry_8` (the LFN entries and the short entry) as deleted, by setting the first byte to `0xE5`. These are consecutive entries, in sector `hdr_entry >> 4` and possibly the next one. If the short entry's sector is not the same sector or the numerically next one (the group crosses a non-contiguous cluster), mark only the short entry. The orphaned long-name entries are ignored by readers.
2. **Cluster chain:** starting from `rec->data_clsut` (skip if 0), follow the chain with `fat_get_next_cluster`, set each FAT entry to `0`, and write the changes back through `fat_cache_save_tab`, which already updates both FAT copies. Write a FAT sector only when the walk leaves it.
3. The FSInfo free-cluster count and next-free hint are not updated. Hosts recompute them, but note this in the test plan.
4. Refuses directories (`FAT_ERR_NOT_FILE`).

Test on a 512-byte-cluster card first (the known compiler-bug case).

## UI

### 1. Toggling: file menu
- In `osRomMenu`, add a last item: **"Add to favorites"** or **"Remove from favorites"**. The 3 existing items keep their indexes. Only ROM files get it. `.srm`, `.mso`, `.txt`, archives and shortcuts do not. It is hidden if `br_path_valid` is 0. Inside `/FAVORITE` (opened from a shortcut) the path is not needed, so the item is shown regardless.
- **Which label?** The check is exact and costs one lookup:
  - If the menu was opened **from a shortcut** (see "Opening a shortcut", `os_fav_src.valid`): "Remove from favorites". It deletes that very shortcut, whatever it is named.
  - Otherwise: if `/FAVORITE/<rec->name>.fav` exists, "Remove from favorites" (deletes it), else "Add to favorites".
  - A PC-named shortcut for a game is therefore not recognised from the game's own folder (the menu says "Add"). Removing it is done from inside `/FAVORITE`. Adding the same game again creates the second, OS-named shortcut. Accepted.
- **Add:**
  1. If the name is longer than 203 characters, "Name too long".
  2. Build the sector in an `osMallocRam(512)` buffer: `br_path`, `/` (unless `br_path` is `/`), `rec->name`, `\n`, and zero padding. Refuse with "Path too long" if it does not fit in 255 characters.
  3. `fat_open_file_by_name("/FAVORITE/<name>.fav", tmp, 1)` creates the one-sector file. **If it returns `FAT_ERR_PATH_NOT_EXIST`, `/FAVORITE` is missing:** create it with `fat_make_dir(tmp, "/FAVORITE")` and repeat the call. This is the same lazy pattern `osSaveSram` uses for `/SAVE` (`os_msed.c`, around line 795). Then `fat_write_file(buf, 1)`, then set the byte size to the text length.
- **Remove:** `fat_delete` on the shortcut found as described under "Which label?".
- The folder holds up to `fat_dir_max` entries (683 with the current RAM map; it was a fixed `OS_MAX_DIR_SIZE` of 512 when this spec was written). Beyond that the listing is cut off, so Add refuses when the folder is full (a failed create is enough).
- On any SD error: `guiPrintError`. A half-created shortcut (record written, sector not) has no path, so it is shown as "Broken shortcut" and can be removed.

### 2. Opening a shortcut
- In `osFileMenu`, add a branch before the generic ROM menu: `str_extension(".fav", rec->name)` calls `osShortcutOpen(rec)`.
- Before reading, save the shortcut's `hdr_entry`, `hdr_entry_8` and `data_clsut` in a global `os_fav_src` (12 bytes plus a `valid` flag). `osFileMenu` clears `valid` at its start for every other file type. Then resolve as above **into the same `rec`** (it is the browser's `br_rec`, which the browser refetches before every use, so overwriting it is safe) and call `osRomMenu(rec)`.
- The `/SAVE` file is keyed by the file name, so it is the same one as when launching from the original folder.
- "Broken shortcut" → "Remove" uses `os_fav_src` the same way.

### 3. The favorites browser
`/FAVORITE` is a normal folder, so no new browser code is needed. The user enters it with B and goes back with A.

**Display names:** `guiDrawBrowser` strips a trailing `.fav` (case-insensitive) when it draws a name, so `Sonic The Hedgehog.sms.fav` is shown as `Sonic The Hedgehog.sms`. This is the only change to `guiDrawBrowser`.
- It applies to the rows and to the full-name area at the bottom (both the first line and the wrapped second line).
- It changes only what is drawn. `rec->name` is left alone, because `osFileMenu` uses it for the `.fav` extension check, and Add and Remove use it for the shortcut name.
- Implementation: compute the display length as `str_length(name) - 4` when the name is longer than 4 characters and ends in `.fav`, and pass that to `gDrawStringMl` in place of the full length (it already takes a maximum length). The wrap point for the second line uses the same shortened length.
- It applies to any file ending in `.fav` in any folder, not only inside `/FAVORITE`, since those files are all shortcuts.
- A file named just `.fav` is not stripped.

## Edge cases
- Same game file name in two folders: they share one shortcut name (`<name>.fav`), so the second Add finds the first one and offers "Remove". Accepted. Saves already work this way.
- Several shortcuts to the same game (for example one made on a PC): each can be removed from inside `/FAVORITE`.
- A shortcut with a missing, relative or over-long path: "Broken shortcut".
- Power loss during Add or Remove: Add is two writes (the record, then the sector), so at worst there is a "Broken shortcut" to remove. Remove writes the directory entry first, then the FAT, so at worst there are lost clusters that a PC disk check fixes.
- `/FAVORITE` created on a PC with other files in it: they are listed and work normally.

## Out of scope
Any marker or colour in listings, favorites of folders, sorting, re-linking broken shortcuts, a shortcut button, copying ROMs, recognising PC-named shortcuts from the game's own folder.

## Testing (manual, Emulicious with the patched jar, then hardware)
- Add, remove, power cycle: shortcuts persist and open.
- Create a shortcut on a PC (a text file with a path, LF, CRLF, a lone CR and `\n\r`, blank lines before the path, trailing spaces, with and without a trailing newline, with a BOM) and check that it opens and launches the game.
- Add 3 games whose names start with the same 4 letters and check on a PC that the short names are all different (`ls -l` or `dir /x` on the mounted card). Also add more than 10 to exercise the retry.
- Open a favorite from `/FAVORITE`, launch it, and confirm the game and its `.srm` are the same as launching the original.
- Rename or move an original on a PC, then open its shortcut: "Broken shortcut", and "Remove" works.
- Remove a PC-named shortcut from inside `/FAVORITE`.
- Remove: check on a PC that the entries are gone, the clusters are freed, and `fsck.vfat` shows no errors (apart from a free-count mismatch, which is expected).
- Add and remove at a directory-sector boundary (the 16th entry), and with a name long enough to need many LFN entries. Deep paths (over 255 characters): navigation works and the menu item is hidden.
- FAT32 card with 512-byte clusters (the known compiler-bug case) and with 4 KB clusters.
- Re-check launch speed, and that the build still fits (26.3 KB of 31.7 KB used now).

## Open questions
1. **Worst-case stack depth.** Measured with the stack watermark (`sms_rst` fills the stack reserve with `0xAA`; main menu > "Memory Usage" reports the deepest use): 212 bytes so far, against a 512-byte reserve. Before relying on that, exercise the remaining paths (favorites add and remove in a deep folder, opening a shortcut, Hex View, Update OS up to the confirmation, a game write from a 512-byte-cluster card) and re-read it. If it grows, raise `STACK_SIZE` (this shrinks the directory capacity) or shorten `br_path`.

## Decisions
- "Remove from favorites" has **no confirmation**. It deletes the shortcut immediately.

## Folder name (test)
The folder is named `FAVORITE` (8 characters, uppercase), not `Favorites`, for now. Emulicious (stock `FAT1632` model) turns a directory entry that has a long name into a file plus a separate folder, so `/Favorites` cannot be created there. A bare 8.3 name works in Emulicious and on real cards. Real FAT32 handles `Favorites` fine (checked with `mkfs.vfat` and `fsck.vfat`). Emulicious also crashes when long-name entries are marked deleted, so do not test Remove in it (see `fat_delete`).

## Implementation notes
Implemented in `src/fat.c`, `src/str.c`, `src/browser.c`, `src/sys_sms.c` and `src/os_msed.c`.
- `fat_make_record`: the short-name number starts from a hash of the name, and the target directory is checked for an existing identical short name (retrying up to 1000 times). `fat_delete` and `fat_set_size` are new. `fat_seek_record` compares names case-insensitively (`str_cmp_len_ncase`), so a hand-written path such as `/games/sonic.sms` matches `/GAMES/Sonic.sms`.
- `browser.c`: `br_path` / `br_path_valid` track the current directory. After a reload the selector is clamped to the new list length (needed after a Remove).
- `sys_sms.c`: a trailing `.fav` is cut from displayed names. The page counter shows `1 of 1` for an empty folder.
- `os_msed.c`: `fav_parse_path`, `fav_state`, `fav_add`, `fav_remove`, `osShortcutOpen`, the new last item of `osRomMenu`, and the `.fav` branch in `osFileMenu`. The shortcut file name limit is 203 characters for the game name (`name.fav` must fit the 207 characters kept by `fat_get_full_record`).
- Not done: a complete worst-case stack measurement (212 bytes so far, see "Open questions"), a real-card test, and switching the folder back to `Favorites`.
- Testing in Emulicious needs a patched jar: the stock card model (`FAT1632`) cannot create long-named folders in the root or delete files. The patch keeps written sectors in a sparse overlay and fixes both.
