# Changelog

All notable changes to FreeCAS Software are recorded here.
The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/).

## [Unreleased]

### Added

- **Native graphical desktop** in `dos/desktop/`: VGA mode 12h (640×480, 16
  colours), planar back buffer, window manager, Program Manager with menus and
  groups, and File Manager, Notepad, Calculator, Clock, Minesweeper, and About.
  Mouse via INT 33h/CuteMouse; keyboard navigation; minimise/close/drag.
- `make payload` now builds both `FREECAS.EXE` (desktop) and `FCSHELL.EXE`
  (text shell). The native shell was renamed to `FCSHELL.EXE`.
- Screenshots: `docs/freecas-desktop.png`, `docs/freecas-notepad.png`.
- Native 16-bit DOS shell in `dos/native/` (OpenWatcom).

## [2.0.0] — 2026-11-27

### Changed

- Renamed the project from **UniCAS** to **FreeCAS** (Free Compute Architectural
  System). Renamed modules, paths, drive layout, environment variables
  (`FREECAS_ROOT*`), registry location (`C:\FREECAS`), and the repository.
- Replaced the Canyon Lake Labs License 1.0 with **CLL-2.0** for the Canyon Lake
  Labs layer. CLL-2.0 is stricter: no commercial use of any kind, no AI use in any
  form, no published derivatives, no cure period, compliance certification,
  indemnity, and arbitration with a class-action waiver.
- Archived CLL-1.0 as `LICENSE-CLL-1.0.md`.
- **Split the project into two repositories**: this one (`FreeCAS-Software`,
  CLL-2.0) and the FreeDOS base (`FreeCAS`, GPLv2). The combined image is
  aggregation of two separate programs.

### Added

- `LICENSING.md` explaining the two-repository, two-license split.
- `NOTICE.md` and `THIRD-PARTY.md` scoped to this repository.
- `docs/ARCHITECTURE.md`, `docs/BUILDING.md`, `docs/TRADEMARKS.md`.
- `docs/PORTING-TO-FREEDOS.md` — the native DOS port plan.
- `CONTRIBUTING.md` and `SECURITY.md`.

### Removed

- FreeDOS configuration, fetch scripts, and image builder. They moved to
  <https://github.com/Canyon-Lake-Labs/FreeCAS>.
- `cloudflared.yml`. Tunnel credentials and IDs do not belong in a public repo.
- Build artifacts and `__pycache__` from version control.

### Verified

- `python3 -m unittest discover -s tests` — 8 tests pass after the rename.

## [1.0.0] — 2026-11

Initial UniCAS release: Python shell, FCL language, three desktops, C++ desktop,
Docker/VNC packaging.
