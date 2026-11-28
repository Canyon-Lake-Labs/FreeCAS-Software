# Architecture (userland)

This repository is the upper layers of FreeCAS. The FreeDOS base is a separate
repository.

```
┌──────────────────────────────────────────────────────────────┐
│ 4  Userland files   C:\  D:\  E:\  drives, registry, FCL apps│  this repo
├──────────────────────────────────────────────────────────────┤
│ 3  Desktop          FreeCAS++ DGE · window manager · apps    │  this repo
├──────────────────────────────────────────────────────────────┤
│ 2  Runtime          FreeCAS shell · FCL · services · SDK     │  this repo
├──────────────────────────────────────────────────────────────┤
│ 1  Base OS          FreeDOS 1.4 · KERNEL.SYS · FreeCOM       │  separate repo, GPLv2
├──────────────────────────────────────────────────────────────┤
│ 0  Firmware         BIOS / VM firmware                        │  —
└──────────────────────────────────────────────────────────────┘
```

Layer 0 and layer 1 are in [FreeCAS](https://github.com/Canyon-Lake-Labs/FreeCAS),
under GPLv2. This repository contains no FreeDOS code.

## Layer 2 — runtime

The command interpreter and the services behind it. Phase 1 is a Python package
in `shell/`:

| Module | Role |
|---|---|
| `freecas.py` | entry point, prompt, command dispatch, drive/path resolving |
| `core.py` | users, permissions policy, registry helpers |
| `syscmd.py` | DOS built-ins (`DIR`, `CD`, `COPY`, `TYPE`, …) |
| `extra.py` | extended commands and desktop launchers |
| `fcl.py`, `fccmd.py`, `fcr.py` | FCL language, compiler/runner, registry |
| `layout.py` | first-boot drive layout |
| `cas.py`, `desk98.py`, `tui.py` | the three desktops |
| `casapi.py` | desktop/app API |

Phase 2 is a native DOS executable, because FreeDOS has no Python. See
`PORTING-TO-FREEDOS.md`.

## Layer 3 — FreeCAS++ desktop

`dos/` is a C++17 desktop stack that renders entirely on the CPU:

- `src/core/` — `freecas` static library: registry, JSON, crypto, net, services
- `src/dge/` — DOS Graphics Engine: raster, canvas, clipping, fonts, images,
  2D/3D, and a presenter
- `src/ui/` — widgets, layout, menus, lists, trees, text areas, themes
- `src/wm/` — window manager, z-order, input routing, painting
- `src/shell/` — taskbar, start menu, icons, notifications
- `src/apps/` — notepad, calculator, explorer, task manager, settings, help

The presenter is the portability seam: `present_x11.cpp` for the hosted build, a
VESA presenter for FreeDOS. Everything above it is platform-neutral.

## Layer 4 — userland files

- `C:` = `drive/` — system, docs, games, user projects
- `D:` = `drive_d/`
- `E:` = `drive_e/`

Paths are confined to their drive root by `resolve()`/`inside()`. That is a
policy boundary for the shell and apps, **not** an OS security boundary.

The registry is JSON at `C:\FREECAS\CONFIG\REGISTRY.FCR`. It stores users, policy,
desktop settings, and app registrations.

## Boot flow — hosted

```
Dockerfile → entrypoint.sh
   ├─ Xvfb :0
   ├─ x11vnc :5900
   ├─ websockify :6080 → noVNC
   └─ loop:
        FREECAS_BOOT=classic → xterm → python3 freecas.py   (default)
        FREECAS_BOOT=modern  → ./dos --size 1280x800
```

## Native DOS build

`dos/desktop/` is the graphical desktop: VGA mode 12h, a planar RAM back buffer,
INT 33h mouse, a window manager, Program Manager, and apps. `dos/native/` is the
text shell. Both are 16-bit OpenWatcom binaries and run on the FreeDOS base.

The desktop is the default boot target (`C:\FREECAS\BIN\FREECAS.EXE`); the text
shell is `FCSHELL.EXE`.

## Boot flow — on the FreeDOS base

```
FreeDOS → FDCONFIG.SYS → COMMAND.COM → FDAUTO.BAT
        → C:\FREECAS\BIN\FREECAS.EXE → desktop → shell → apps
```

`FDAUTO.BAT` comes from the base repository. It launches `FREECAS.EXE` only if
that file exists.

## Design rules

1. **No FreeDOS code in this repository.** The base is a separate program. Do not
   copy kernel, FreeCOM, or utility source here.
2. **The presenter is the only platform-specific code.** New platforms add a
   presenter; they do not fork the desktop.
3. **Drives are shared.** The Python shell and the C++ desktop use the same
   `C:`/`D:`/`E:` trees and, where possible, the same registry.
4. **The shell stays the entry point.** Desktops are launched from the prompt and
   return to it.
5. **The attachment path is `C:\FREECAS\BIN\FREECAS.EXE`.** Keep it stable.

## Known gaps

- The Python shell is not sandboxed; app plugins run unsandboxed Python.
- `PING` is a TCP-connect probe; `TRACERT` is unsupported.
- The C++ desktop needs X11 in the hosted build; the VESA presenter does not exist
  yet.
- DOS is single-tasking, so the desktop cannot be preemptively multitasking.
