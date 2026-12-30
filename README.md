# AtrUtil

A Windows tool for Atari 8-bit disk images (ATR, XFD and DCM), with SpartaDOS support, bootable menus, drag and drop, and many fixes.

This is an updated version of **AtrUtil 1.13 by Ken Siders** (1998), with additions and fixes by **TjLaZer**. Ken's source for the Windows program isn't available, so the new features are compiled separately and patched into his original program.

![AtrUtil main window](docs/images/main-window.png)

## Download

Get [`AtrUtil.exe`](AtrUtil.exe) (version 1.14.8). There is nothing to install. The original needs `MFC40.DLL`, and so does this version; Windows normally includes it.

Changes stay in a work copy until you press **Save**. Even so, keep a backup of disks you care about.

## Features

### Disk formats

| Format | Read | Write |
|---|---|---|
| Atari DOS 2.0, DOS 2.5 | Yes | Yes |
| MyDOS, with subdirectories, up to 16 MB | Yes | Yes |
| SpartaDOS 2.x / 3.x, SpartaDOS X, BW-DOS, up to 16 MB | Yes | Yes |
| SpartaDOS 1.x | Yes | No, but **Convert** makes a 2.x copy |
| KBoot disks | Yes | Yes |

- Creates 90K, 130K, 180K, 360K, 720K and custom sizes.
- Opens ATR, XFD and DCM. Saves ATR and XFD.
- Recognizes disks with the wrong extension, such as an XFD named `.atr`. (Which the old program was notorius for doing if you weren't paying attention!)

### Bootable menus

**Add Menu** makes a disk start with a menu that loads its XEX programs. No DOS is needed.

![Add Menu window with live preview](docs/images/add-menu.png)

- Live preview using the files on your disk
- 12 color themes, two title sizes and four item sizes
- Keyboard or joystick, multiple pages, subdirectories
- Works on DOS 2.0, DOS 2.5, MyDOS and SpartaDOS 2.x disks from 90K to 16 MB
- Needs an Atari with 48K. Programs that load more files later through `D:` still need a DOS.

<details>
<summary><b>Click here to see all themes, sizes and keys</b></summary>

![Menu theme guide](docs/images/menu-themes.png)

</details>

### Write DOS

**Write DOS** copies the DOS from one of your own boot disks onto the open disk: Atari DOS 2.0/2.5, MyDOS, SpartaDOS 2.x/3.x or BW-DOS. No DOS is included.

### Working with files

- Drag files and folders in from Windows, and out again
- Drag between two AtrUtil windows to copy from disk to disk
- **View As** hex, ATASCII text or a BASIC listing
- **New Dir** for MyDOS and SpartaDOS disks

The [manual](docs/MANUAL.txt) covers all of this in detail. The [changelog](CHANGELOG.md) lists every version, including the bugs fixed from 1.13.

## What has been tested

| | Tested with |
|---|---|
| Disk formats | Automated tests that check every file and the free space map |
| Menus | Atari800 emulator, plus random test programs in a 6502 simulator |
| Write DOS | MyDOS 4.53 on a 360K disk. Other DOS versions have not been tried yet. |

Reports from real hardware are welcome. Please open an issue and attach the disk image if you can.

## Building

You need:

- The original `AtrUtil.exe` **1.13**, which is not in this repository (SHA-1 `ecea044afc46295d3c9bf2c7c7d38132b0e72733`)
- Python 3.9 or later with `pefile` (on Windows, also `tzdata`)
- `i686-w64-mingw32-gcc` and its binutils

```
python source/build.py path/to/original/AtrUtil.exe AtrUtil.exe
```

To change the Atari menu, edit `source/menu/menu.s` or `boot.s`, then run `source/menu/mk.sh` before building. That needs `ca65` and `ld65` from [cc65](https://cc65.github.io/).

| File | What it is |
|---|---|
| `source/sparta.c` | All the added Windows code |
| `source/build.py` | Patches the original program |
| `source/menu/` | The Atari menu, in 6502 assembly |
| `source/menu_bin.h` | The assembled menu, made by `mk.sh` |
| `source/preview_data.h` | Colors and letters for the menu preview |

## Credits

**Ken Siders** (d. 2017) wrote AtrUtil, along with MakeATR and other tools that Atari users still rely on. AtrUtil is his program, and this version keeps his name and copyright in the About box. His notes on [Atari disk formats](https://atari.fox-1.nl/disk-formats-explained/) are still online. This update is dedicated to his memory.

**TjLaZer** - everything since 1.13:

- SpartaDOS support and the 1.x to 2.x converter
- MyDOS subdirectories, DOS 2.5 writing, 360K and 720K disks
- Bootable menus with themes and live preview
- Write DOS
- Drag and drop, View As, New Dir
- Fixes for bugs in the original

AtrUtil 1.13 is Copyright © 1998 Ken Siders, who released it as freeware. This version is also free. It comes with no warranty.
