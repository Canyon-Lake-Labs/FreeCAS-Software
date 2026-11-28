# FreeCAS Desktop (DOS)

A Windows 3.1-style graphical desktop for the FreeCAS base, written in 16-bit C
and built with OpenWatcom.

- **Video:** VGA mode 12h, 640×480, 16 colours
- **Rendering:** planar RAM back buffer, copied to the four VGA planes
- **Mouse:** INT 33h via CuteMouse (`CTMOUSE.EXE`)
- **Font:** the VGA BIOS 8×8 font at `F000:FA6E`

## Features

- **Program Manager** with File, Options, Window and Help menus
- Groups: **Main**, **Accessories**, **Games**
- Applications:
  - **File Manager** — browse the C: tree, open directories
  - **Notepad** — type, edit, and save `C:\NOTEPAD.TXT` with F2
  - **Calculator** — four-function calculator
  - **Clock** — analog and digital, updates every second
  - **Minesweeper** — 9×9, 10 mines, right-click to flag
  - **About FreeCAS**
- Window manager: focus, drag by the title bar, minimise, close, cascade, tile
- Minimised windows become desktop icons; click to restore
- Keyboard navigation in Program Manager (arrows + Enter) and Notepad

## Build

```sh
make WATCOM=/path/to/openwatcom
```

Output: `freecas.exe`.

To build both the desktop and the text shell and assemble the payload:

```sh
./dos/native/mkpayload.sh
```

Then, in the FreeCAS base repository:

```sh
make image FREECAS_PAYLOAD=/path/to/FreeCAS-Software/build/payload
```

The base boot script launches `C:\FREECAS\BIN\FREECAS.EXE`.

## Controls

| Action | Input |
|---|---|
| launch a program | double-click its icon, or arrows + Enter |
| move a window | drag the title bar |
| close / minimise | `X` / `_` in the title bar |
| save in Notepad | F2 |
| flag in Minesweeper | right-click |
| back to FreeCOM | File → Exit Windows |

## Roadmap

Windows 3.1 conventions worth adding next:

- Program Manager groups with drag-and-drop program items
- File Manager with a drive bar, directory tree, and file associations
- Control Panel: colours, desktop pattern, mouse speed, sound
- Write/Paint, Cardfile, Calendar, Terminal
- Clipboard and app-to-app messaging
- VESA 640×480×256 / 800×600 for more colours
- PC speaker sounds and a screensaver
- `INT 10h AX=1130h` font fallback for non-standard VGA BIOSes

## Limitations

- 640×480×16 only. No VESA or high-colour modes yet.
- Single-tasking; no clipboard, file dialogs, or drag-and-drop of icons.
- The ROM font location is the standard VGA BIOS address. A fallback via
  `INT 10h AX=1130h` is a planned hardening step.

## License

Canyon Lake Labs License 2.0. See the repository `LICENSE`.
