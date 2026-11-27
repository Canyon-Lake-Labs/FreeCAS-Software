# Third-party components

FreeCAS is built on and distributed with third-party software. Nothing in the
Canyon Lake Labs License (CLL-2.0) applies to the components below, and CLL-2.0
does not restrict any right you have under their licenses.

This file is the authoritative list. If you add a third-party component, add it
here **before** committing it.

## FreeDOS

| Component | Upstream | License | Vendored? |
|---|---|---|---|
| FreeDOS kernel (`KERNEL.SYS`) | <https://github.com/FDOS/kernel> | GPL-2.0 | No — fetched by `scripts/fetch-freedos.sh` |
| FreeCOM (`COMMAND.COM`) | <https://github.com/FDOS/freecom> | GPL-2.0 | No — fetched by `scripts/fetch-freedos.sh` |
| FreeDOS utilities (`FDISK`, `FORMAT`, `SYS`, `ATTRIB`, `MEM`, `DEBUG`, …) | <https://github.com/FDOS> (one repository per utility) | Mostly GPL-2.0; some public domain or other permissive terms — check each repository | No — use a FreeDOS release image or fetch individually |
| FreeDOS 1.4 distribution image | <https://www.freedos.org/download/> | Mixed; GPL-2.0 for the core, other licenses per package | No — downloaded by the image script |

FreeDOS is a registered trademark of the FreeDOS project. FreeCAS is an
independent project and is not endorsed by the FreeDOS project.

### GPLv2 compliance

If you distribute a FreeCAS image, a disk, a download, or a hosted copy that
contains FreeDOS binaries, you must:

1. Include the full text of GPLv2 (`third-party/GPL-2.0.txt`).
2. Provide the complete corresponding source for the exact FreeDOS binaries you
   distribute, or a written offer valid for three years.
3. Keep all FreeDOS copyright and license notices intact.
4. Not impose any CLL-2.0 term on the FreeDOS components.

The `scripts/fetch-freedos.sh` and `scripts/mkimage.sh` scripts pin versions so
the corresponding source is reproducible.

## Build and runtime dependencies (not distributed)

These are linked or used at build time. They are not part of this repository.
Check each project's license before distributing binaries.

| Dependency | Used by | License |
|---|---|---|
| Python 3 | `shell/` | PSF License |
| Tk / tkinter | `shell/` (desktop UI) | Tcl/Tk License (BSD-style) |
| ncurses | `shell/tui.py` | X11-style |
| CMake | `dos/` build | BSD-3-Clause |
| libX11, libXext | `dos/` presenter | MIT / X11 |
| FreeType | `dos/` font rendering | FTL or GPLv2 |
| libpng, zlib | `dos/` images | libpng License, zlib License |
| OpenSSL | `dos/` crypto/net | Apache-2.0 |
| Xvfb, x11vnc, noVNC, websockify | container runtime | MIT / GPL-2.0 / MPL-2.0 (check each) |
| Debian base image | container | Mixed; see Debian copyright file |

## Adding a component

1. Confirm the license is compatible with the way you are using it.
2. If it is GPLv2, keep it in a separate program or directory, never linked into
   CLL-licensed code.
3. Add a row to the table above, with the exact version and license.
4. Put the license text in `third-party/`.
5. Update `docs/LICENSE-MAP.md`.
