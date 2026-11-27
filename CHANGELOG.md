# Changelog

All notable changes to FreeCAS are recorded here.
The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/).

## [2.0.0] — 2026-11-27

### Changed

- Renamed the project from **UniCAS** to **FreeCAS** (Free Compute Architectural
  System). Renamed modules, paths, drive layout, environment variables
  (`FREECAS_ROOT*`), registry location (`C:\FREECAS`), and the GitHub repository.
- Replaced the Canyon Lake Labs License 1.0 with **CLL-2.0** for the Canyon Lake
  Labs layer. CLL-2.0 is stricter: no commercial use of any kind, no AI use in any
  form, no published derivatives, no cure period, compliance certification,
  indemnity, and arbitration with a class-action waiver.
- Adopted a **split-license** repository: FreeDOS stays GPLv2, the FreeCAS layer is
  CLL-2.0, and the two are aggregated as separate programs.
- Archived CLL-1.0 as `LICENSE-CLL-1.0.md` for reference.

### Added

- `NOTICE.md`, `THIRD-PARTY.md`, `third-party/`, and `docs/LICENSE-MAP.md` to make the
  license boundary explicit.
- FreeDOS base scaffolding: `freedos/FDCONFIG.SYS`, `freedos/FDAUTO.BAT`,
  `freedos/FREECAS.TXT`.
- `scripts/fetch-freedos.sh` — fetch and pin the FreeDOS kernel and FreeCOM sources.
- `scripts/mkimage.sh` — build a bootable FreeDOS 1.4 image with the FreeCAS boot
  configuration and drive tree.
- `docs/PORTING-TO-FREEDOS.md` — the real port plan for a native DOS userland.
- `docs/ARCHITECTURE.md`, `docs/BUILDING.md`, `docs/TRADEMARKS.md`.
- `CONTRIBUTING.md` and `SECURITY.md`.

### Removed

- `cloudflared.yml` from the repository. Tunnel credentials and IDs do not belong
  in a public repo.
- Build artifacts and `__pycache__` from version control.

### Verified

- `python3 -m unittest discover -s tests` — 8 tests pass after the rename.

## [1.0.0] — 2026-11

Initial UniCAS release: Python shell, FCL language, three desktops, C++ desktop,
Docker/VNC packaging.
