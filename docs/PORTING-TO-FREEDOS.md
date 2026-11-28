# Porting FreeCAS to FreeDOS

This is the real work behind "based on FreeDOS." It is a port, not a rename, and
it is not finished. This document is the plan and the acceptance criteria.

## Progress (2026-11-27)

| Milestone | State |
|---|---|
| M0 — DOS toolchain | **Done.** OpenWatcom builds 16-bit binaries. |
| M1 — text shell on FreeDOS | **Done.** `dos/native/FCSHELL.EXE` runs `DIR`, `CD`, `TYPE`, `VER`. |
| M2 — graphical desktop | **Done.** `dos/desktop/FREECAS.EXE` is a VGA mode 12h desktop with a window manager and apps. |
| M3 — mouse and keyboard | **Done.** INT 33h via CuteMouse; BIOS keyboard. |
| M4 — bootable image | **Done.** The base builds an image with the payload and launches it. |
| VESA / high colour | **Not started.** Mode 12h is 640×480×16. |
| Networking (mTCP) | **Not started.** |

The next real milestone is the VESA presenter, which unlocks the graphical desktop.

## Goal

A FreeDOS 1.4 machine boots, runs `AUTOEXEC.BAT`, starts `FREECAS.EXE`, and lands
on the FreeCAS desktop, with the same drives, registry, and apps the hosted
build has today.

## Non-goals

- Do not modify or fork the FreeDOS kernel or FreeCOM.
- Do not try to run CPython on FreeDOS. It does not fit in the memory model and
  is not a realistic target.
- Do not ship a Linux desktop and call it FreeDOS.

## What blocks the current code

| Dependency | Where | Why it blocks |
|---|---|---|
| CPython 3 + Tk | `shell/` | No Python, no Tk on FreeDOS |
| POSIX (`os`, `shutil`, `readline`) | `shell/` | Different filesystem and console API |
| X11 | `dos/src/dge/present_x11.cpp` | No X server on FreeDOS |
| FreeType + libpng | `dos/` | Optional on DOS, expensive in real mode |
| OpenSSL | `dos/src/core/` | No POSIX sockets/TLS stack |
| `std::thread` | `dos/src/core/services.cpp` | DOS is single-tasking, no threads |
| CMake | build | Fine on the host, useless on DOS |

## Approach

Keep two build targets from one source tree:

1. **Hosted** — what exists today. X11 presenter, Python shell, Docker. Used for
   development, screenshots, and the web demo.
2. **DOS** — DJGPP 32-bit protected mode, VESA presenter, native shell. Used for
   the FreeDOS image.

The presenter and the shell are the only places that fork. The core, the window
manager, the widget toolkit, the apps, and the registry stay shared.

### Toolchain

Use **DJGPP** (GCC for 32-bit protected mode DOS with CWSDPMI) for both the
desktop and the native shell.

- It supports C++17, which `dos/` already needs.
- It gives a flat 32-bit address space, so the DGE framebuffer code does not need
  bank switching in the general case.
- `CWSDPMI.EXE` provides the DPMI host. FreeDOS can load it, or the kernel's own
  DPMI provider can be used.

Alternative: **OpenWatcom** for 16-bit real-mode builds. Smaller binaries and no
DPMI extender. The text shell in `dos/native/` uses OpenWatcom; the C++17 desktop
does not fit 16-bit real mode without rewrites, so DJGPP remains the plan for the
desktop.

Alternative: **ia16-elf-gcc** for 16-bit. Same objection.

### Build

DOS builds use a generated `MAKEFILE` rather than CMake:

```
make -f dos/Makefile.dos            # requires DJGPP in PATH
```

CMake stays for the hosted build. Keep the source lists in one place, or accept
that the two build files must be kept in sync.

## Port tasks

### 1. VESA presenter (`src/dge/present_vesa.cpp`)

Replace `present_x11.cpp`. Steps:

1. `INT 10h, AX=4F00h` — read VBE controller info.
2. `INT 10h, AX=4F01h` — read mode info for `800x600x32` (fallback `640x480x8`,
   then mode `13h`).
3. `INT 10h, AX=4F02h` — set the mode with the linear framebuffer bit.
4. Map the framebuffer. With DJGPP + CWSDPMI, use the physical address mapping
   provided by the extender (or `__dpmi_physical_address_mapping`).
5. Copy the DGE back buffer to the framebuffer with a `memcpy` on the linear
   path, or bank-switch on the fallback path.

Keep the existing `Presenter` interface (`init`, `present`, `shutdown`,
`save_png` in headless mode) so nothing above it changes.

Acceptance: `freecas.exe --headless --frames 60` writes a correct PPM/PNG on the
host, and the same code presents to a VESA screen under DOSBox-X.

### 2. Input (`src/dge/input_dos.cpp`)

- Keyboard: `INT 16h`, `AH=00h/01h/02h`. Translate scan codes to the existing
  key events. Handle `Ctrl+Alt+Del`, `Alt+Tab` if the shell wants it.
- Mouse: `INT 33h`. Translate to the existing pointer events. If no mouse driver
  is loaded, degrade gracefully.

Acceptance: desktop navigation, window drag, and text entry work in DOSBox-X.

### 3. Time

Replace `std::chrono::steady_clock` calls with a `uclock()`-based or PIT-based
tick source behind the existing clock abstraction. Keep the hosted
implementation.

### 4. Threads and services

`std::thread`, `std::mutex`, and `std::condition_variable` must go. Rewrite the
service loop as a single cooperative event loop:

```
while (running) {
    pump_input();
    run_due_timers();
    dispatch_messages();
    if (dirty) present();
    idle();            // INT 28h or hlt
}
```

Audit `src/core/services.cpp` for blocking calls. Any long operation (file copy,
network) must yield.

### 5. Networking

Two options:

- **mTCP** (<http://www.brutman.com/mTCP/>) — a proven DOS TCP/IP stack with a
  sockets-like API. Use it for `PING`, HTTP, and any service that needs the net.
- **Watt-32** — larger, BSD-sockets-like.

TLS is the hard part. OpenSSL will not fit. Either ship plain HTTP only, or use a
small TLS implementation (BearSSL) against mTCP. Default to **no network** in the
DOS build; make it a compile-time option.

### 6. Crypto

Keep the small hash/HMAC code, drop OpenSSL from the DOS target. If a feature
needs TLS, gate it behind `FREECAS_WITH_TLS`.

### 7. Filesystem

- Use DJGPP's `open`/`read`/`write`/`_dos_findfirst` wrappers.
- Paths are `C:\...` with backslashes. The existing `resolve()` logic maps
  cleanly; port it to a small C++ path module shared by the shell and desktop.
- Long file names: FreeDOS supports LFN, but not every boot configuration does.
  Treat 8.3 as the floor and LFN as an enhancement.
- Case-insensitivity: DOS is case-insensitive; the hosted shell already emulates
  this.

### 8. Memory

- The DGE back buffer at 800x600x32 is ~1.9 MB. That needs DPMI memory, not the
  640K conventional area. Confirm the extender can allocate it.
- For 640x480x8, the buffer is 300 KB — safe in most configurations.
- Avoid large stack allocations; increase the DJGPP stack explicitly.

### 9. The Python shell

Three options, in order of preference:

1. **Native shell.** Port the command set (`syscmd.py`, `extra.py`, `core.py`) to
   C++ in `shell/dos/`, sharing the path/registry code with the desktop. Port the
   FCL parser (`fcl.py`) — it is small and mostly string handling.
2. **Hosted shell only.** Keep Python for the web demo; the DOS image boots
   straight to the desktop. Simpler, but loses the `C:\FREECAS>` prompt on DOS.
3. **Embed a scripting language.** Lua or a tiny Forth instead of Python. Only if
   option 1 proves too large.

Option 1 is the target. Option 2 is an acceptable intermediate milestone.

### 10. Fonts and images

`dos/` currently uses FreeType and libpng. On DOS:

- Use the built-in bitmap font for UI text.
- Decode only the image formats you actually ship (BMP and PCX are trivial; PNG
  needs zlib, which is portable but adds size).
- Make FreeType and libpng optional at compile time.

### 11. Registry and drives

`REGISTRY.FCR` is JSON, and `src/core/json.cpp` is portable. Keep the same file
and the same schema. The DOS image should ship the same `drive/` tree, with file
names normalized to 8.3 where needed.

## Milestones

| Milestone | Deliverable | Done when |
|---|---|---|
| M0 | DJGPP builds a hello-world `FREECAS.EXE` | Runs in DOSBox-X |
| M1 | VESA presenter | Desktop renders at 640x480 |
| M2 | DOS input | Keyboard and mouse drive the WM |
| M3 | Cooperative loop | Desktop runs 10 minutes without hanging |
| M4 | Native shell | `DIR`, `CD`, `COPY`, `TYPE`, `FCLRUN` work |
| M5 | Bootable image | the base repo's `make image FREECAS_PAYLOAD=…` boots to FreeCAS |
| M6 | Optional: mTCP | `PING` works on a DOS build |

## Test matrix

- DOSBox-X (default, 640x480 and 800x600)
- QEMU with SeaBIOS and a raw FAT image
- Real hardware with VBE 2.0 (optional)
- Hosted regression suite (`python3 -m unittest discover -s tests`) must stay green

## Risks

- **Memory.** A 32-bit framebuffer plus the widget tree may exceed comfortable
  DPMI limits on low-memory machines. Mitigate with 8-bit modes and lazy app
  loading.
- **No threads.** Any blocking call freezes the UI. Audit early.
- **Toolchain drift.** DJGPP is maintained but niche; pin a version in
  `docs/BUILDING.md`.
- **Scope.** This is a multi-month port, not a weekend rename. Plan accordingly.

## What to do next

1. Get M0 working: a DJGPP build of a trivial `FREECAS.EXE` that prints text.
2. Write `present_vesa.cpp` against the existing presenter interface.
3. Move the shell's command table into a portable C++ module so both the hosted
   and DOS shells share it.
4. Only then touch the image script.
