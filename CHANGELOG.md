# Changelog


## 1.14.8

- Add Menu shows a preview of the menu with the files of the disk.
- Menu items can be small, tall, wide or large.
- Short lists can be centered.
- Open looks at what is in the file, not only at its name: an XFD named .atr or an ATR named .xfd opens, and Save As offers ATR for it.
- Clear messages for files that are not disks, instead of (Code 0).
- Fixed from 1.13: an ATR with a damaged header closed the program.

## 1.14.7

- Seven more menu themes: Silver, Amber, Paper, C64, Ocean, Fire, Neon.
- The menu title can be small or large.

## 1.14.6

- Add Menu button: the disk starts with a menu that loads its programs, in five themes.
- Write DOS button: copies the DOS from a boot disk of yours.
- Wider buttons.  About box shows the date of the build.

## 1.14.5

- Create has 360K (1440 sectors) and 720K (2880 sectors) choices.
- XFD files of 360K and 720K can be opened and saved.
- Fixed from 1.13: new double density MyDOS disks of some sizes, 360K among them, reserved one sector too many.  They now match MyDOS 4.53.

## 1.14.4

- Drag files and directories out of the list, to Windows or to a second AtrUtil window.

## 1.14.3

- Drag and drop from Windows.
- View As: hex, ATASCII text or BASIC listing.
- Fixed from 1.13: a single density or enhanced density ATR was saved as XFD (no ATR header) unless you changed the file type.
- The name you type when saving (.atr or .xfd) picks the format.

## 1.14.2

- Convert button: makes a SpartaDOS 2.x copy of a 1.x disk.
- Changing a 1.x disk explains why it is read-only and offers to convert.
- New Dir button for SpartaDOS 2.x and MyDOS disks.
- Insert and Delete work on DOS 2.5 enhanced density disks.
- MyDOS subdirectories open by double-click.
- MyDOS images up to 65535 sectors (16 MB) work.
- Fixed: directory shown after Save (1.14, 1.14.1).
- Fixed from 1.13: Create with 65535 sectors never finished.
- Fixed from 1.13: Sort removed MyDOS subdirectories from the disk.
- Fixed from 1.13: an empty file shared a sector with the next file.
- Fixed from 1.13: a damaged file with a looped chain could hang it.
- Fixed from 1.13: wrong free sector counts on new DOS 2.5 disks.

## 1.14.1

- File counts corrected.

## 1.14

- SpartaDOS support.

## 1.13

- The last version by Ken Siders, December 5, 1998.
