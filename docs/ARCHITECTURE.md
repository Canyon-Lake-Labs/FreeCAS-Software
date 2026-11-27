# Architecture

FreeCAS is built in four layers. Only layers 2–4 are Canyon Lake Labs material;
layer 1 is FreeDOS and keeps its own license.

```
┌──────────────────────────────────────────────────────────────┐
│ 4  Userland        C:\  D:\  E:\  drives, registry, FCL apps  │  CLL-2.0
├──────────────────────────────────────────────────────────────┤
│ 3  Desktop         FreeCAS++ DGE · window manager · apps      │  CLL-2.0
├──────────────────────────────────────────────────────────────┤
│ 2  Runtime         FreeCAS shell · FCL · services · SDK       │  CLL-2.0
├──────────────────────────────────────────────────────────────┤
│ 1  Base OS         FreeDOS 1.4 · KERNEL.SYS · FreeCOM         │  GPLv2
├──────────────────────────────────────────────────────────────┤
│ 0  Firmware        BIOS / VM firmware (CSM for UEFI hosts)    │  —
└──────────────────────────────────────────────────────────────┘
```

## Layer 1 — FreeDOS

FreeDOS provides the boot sector, `KERNEL.SYS`, `COMMAND.COM` (FreeCOM), FAT12/16/32
with long file names, and the standard DOS interrupt services. It is GPLv2. FreeCAS
does not modify it. See `../THIRD-PARTY.md`.

Configuration lives in `../freedos/`:

- `FDCONFIG.SYS` — `HIMEMX`/`JEMM386` memory managers, `DOS=HIGH,UMB`, codepage
- `AUTOEXEC.BAT` — `SET PATH`, `SET FREECAS=`, launch `FREECAS.EXE`

## Layer 2 — FreeCAS runtime

The runtime is the command interpreter and the services behind it.

**Phase 1 (today, hosted).** A Python package in `../shell/`:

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

**Phase 2 (target).** A native DOS executable, because FreeDOS has no Python.
The shell is ported to C/C++ and linked against the same DOS services the C++
desktop already uses. See `PORTING-TO-FREEDOS.md`.

## Layer 3 — FreeCAS++ desktop

`../dos/` is a C++17 desktop stack that renders entirely on the CPU:

- `src/core/` — `freecas` static library: registry, JSON, crypto, net, services
- `src/dge/` — DOS Graphics Engine: raster, canvas, clipping, fonts, images,
  2D/3D, and a presenter
- `src/ui/` — widgets, layout, menus, lists, trees, text areas, themes
- `src/wm/` — window manager, z-order, input routing, painting
- `src/shell/` — taskbar, start menu, icons, notifications
- `src/apps/` — notepad, calculator, explorer, task manager, settings, help

Presenters are the portability seam: `present_x11.cpp` today, a VESA presenter on
FreeDOS tomorrow. Everything above the presenter is platform-neutral.

## Layer 4 — userland

- `C:` = `../drive/` — system, docs, games, user projects
- `D:` = `../drive_d/` — optional data drive
- `E:` = `../drive_e/` — optional data drive

Paths are confined to their drive root by `resolve()`/`inside()`. That is a
policy boundary for the shell and apps, **not** an OS security boundary: code you
run inside has the same filesystem access as the process.

The registry is a JSON document at `C:\FREECAS\CONFIG\REGISTRY.FCR`. It stores
users, policy, desktop settings, and app registrations.

## Boot flow — phase 1 (hosted)

```
Dockerfile → entrypoint.sh
   ├─ Xvfb :0
   ├─ x11vnc :5900
   ├─ websockify :6080 → noVNC
   └─ loop:
        FREECAS_BOOT=classic → xterm → python3 freecas.py   (default)
        FREECAS_BOOT=modern  → ./freecas --size 1280x800
```

## Boot flow — phase 2 (target)

```
BIOS → boot sector → KERNEL.SYS → FDCONFIG.SYS
     → COMMAND.COM → AUTOEXEC.BAT → FREECAS.EXE
     → DGE VESA presenter → desktop → shell → apps
```

## Design rules

1. **Never modify layer 1.** FreeDOS stays stock and GPLv2. FreeCAS adapts to it.
2. **The presenter is the only platform-specific code.** New platforms add a
   presenter; they do not fork the desktop.
3. **Drives are shared.** The Python shell and the C++ desktop use the same
   `C:`/`D:`/`E:` trees and, where possible, the same registry.
4. **The shell stays the entry point.** Desktops are launched from the prompt and
   return to it. They do not replace the boot path.
5. **No hidden network access.** Network features are opt-in and documented.

## Known gaps

- The Python shell is not sandboxed; app plugins run unsandboxed Python.
- `PING` is a TCP-connect probe; `TRACERT` is unsupported.
- The C++ desktop needs X11 today; the VESA presenter does not exist yet.
- FreeDOS's single-tasking model means the desktop cannot be preemptively
  multitasking. The WM is cooperative.
