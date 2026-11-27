# Third-party components

This repository contains only Canyon Lake Labs code. It does **not** contain
FreeDOS or any other third-party source. The dependencies below are used at build
time or linked at runtime; they are not part of this repository.

**FreeDOS is not a dependency of this repository.** It is a separate project in a
separate repository: <https://github.com/Canyon-Lake-Labs/FreeCAS>. If you combine the
userland with that base into one image, the FreeDOS parts remain GPLv2 and you
must satisfy GPLv2 for them separately.

## Build and runtime dependencies (not distributed)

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

## Adding a dependency

1. Confirm the license is compatible with how you use it.
2. Do not copy GPL code into this repository. Link it as a separate library or
   process instead, and only if the license permits it.
3. Add a row above with the exact version and license.
4. If you redistribute the dependency, include its license text in your
   distribution.

## FreeDOS

FreeDOS is GPLv2 and belongs to the FreeDOS project. It lives in the base
repository, not here. Do not copy FreeDOS source into this repository.
