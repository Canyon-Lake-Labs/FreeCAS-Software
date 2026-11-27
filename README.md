# FreeCAS

**Free Compute Architectural System** — a DOS-compatible computing environment
built on FreeDOS, with a Canyon Lake Labs userland.

> Previously known as **UniCAS**.

![FreeCAS 2.0 booting on FreeDOS 1.4](docs/freedos-boot.png)

*The built image booting FreeDOS 1.4 into the FreeCAS prompt (QEMU, 720×400).*

---

## Status (read this first)

| Layer | State |
|---|---|
| FreeCAS userland (shell, desktops, FCL, SDK) | Working. Runs today. |
| FreeCAS++ desktop (`dos/`) | Working. Builds with CMake, renders on the CPU. |
| FreeDOS base integration | **Scaffolded, not finished.** Scripts, configs, and a port plan exist. |
| Bootable FreeDOS 1.4 image with FreeCAS boot config | **Working.** Verified booting in QEMU. |
| FreeCAS userland running on FreeDOS | **Not yet.** Requires the DOS port in `docs/PORTING-TO-FREEDOS.md`. |

This repository is honest about that gap. The current userland is a hosted
environment: Python/Tk and a C++17/X11 desktop that run on Linux and inside the
container. It is not yet a program that runs on FreeDOS. Making it one is a port
— replacing Tk and X11 with DOS video, keyboard, and file APIs — not a rename.

## Licensing — two licenses, no overlap

**Start here: [`LICENSING.md`](LICENSING.md).** It explains, in one page, which
license covers which files and why FreeDOS cannot be put under CLL-2.0.

FreeCAS is **not** a single-license project, and it cannot lawfully be one,
because FreeDOS is GPLv2 and GPLv2 cannot be relicensed.

| Material | License | You may… |
|---|---|---|
| FreeDOS kernel, FreeCOM, utilities | **GPLv2** (`third-party/GPL-2.0.txt`) | use, modify, redistribute, **including commercially** |
| Canyon Lake Labs code (`shell/`, `dos/`, `sdk/`, `drive/`, `docs/`, …) | **CLL-2.0** (`LICENSE`) | run and study free for personal use; redistribute unmodified only; **no** commercial use, **no** AI use, **no** published forks |

Read [`NOTICE.md`](NOTICE.md) for the exact file-by-file split and
[`docs/LICENSE-MAP.md`](docs/LICENSE-MAP.md) for the reasoning.

**CLL-2.0 is not an open source license.** It is source-available and
all-rights-reserved. The FreeDOS components are open source; the FreeCAS layer is
not. If you were looking for an OSI-approved license for the whole thing, this is
not it, by design.

## Layout

```
FreeCAS/
├── LICENSE                  CLL-2.0 (the FreeCAS layer)
├── LICENSE-CLL-1.0.md       archived v1 license
├── third-party/GPL-2.0.txt     GPLv2 (FreeDOS layer)
├── NOTICE.md                who owns what
├── THIRD-PARTY.md           component list and upstream links
├── README.md
├── shell/                   FreeCAS shell, DESK98, CAS, TUI, FCL, tools (Python)
├── dos/                     FreeCAS++ core, DGE renderer, WM, apps (C++17)
├── sdk/                     app SDK and samples
├── drive/                   C: drive  (drive_d/ = D:, drive_e/ = E:)
├── freedos/                 FDCONFIG.SYS, AUTOEXEC.BAT, image recipe
├── scripts/                 fetch-freedos.sh, mkimage.sh
├── docs/                    architecture, licensing, porting, building
└── tests/                   Python test suite
```

## Run the userland

```sh
# Shell only (no container)
cd shell
python3 freecas.py

# Full environment over VNC/noVNC
docker build -t freecas .
docker run -d --name freecas --cap-drop ALL --security-opt no-new-privileges \
  -p 127.0.0.1:6080:6080 \
  -v "$PWD/drive:/drive" -v "$PWD/drive_d:/drive_d" -v "$PWD/drive_e:/drive_e" \
  -e FREECAS_ROOT_D=/drive_d -e FREECAS_ROOT_E=/drive_e freecas
```

Open <http://127.0.0.1:6080>. The prompt is `C:\FREECAS>`. Type `HELP`.

- `DESK98` — Windows 98-style desktop
- `CAS` — Windows 3.1-style desktop
- `TUI` — text-mode two-pane file manager
- `FCLRUN`, `FCLBUILD`, `FCLDEBUG` — the FCL language

Set `FREECAS_BOOT=modern` to boot the C++ desktop instead of the shell.

## Build the C++ desktop

```sh
cmake -S dos -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)" --target dos dos_tests
./build/dos_tests
```

Needs X11, Xext, FreeType, libpng, zlib, OpenSSL, and a C++17 compiler. The
container build takes care of these.

## FreeDOS base

```sh
./scripts/fetch-freedos.sh          # clones FDOS kernel + FreeCOM into vendor/freedos
./scripts/mkimage.sh                # builds a FAT image with FreeDOS + FreeCAS configs
```

`mkimage.sh` currently produces a **FreeDOS + FreeCOM** image with the FreeCAS
boot menu and drive layout. It does **not** yet contain a DOS build of the
FreeCAS userland, because that port is not finished. See
[`docs/PORTING-TO-FREEDOS.md`](docs/PORTING-TO-FREEDOS.md).

## Tests

```sh
python3 -m unittest discover -s tests -v
```

## Documentation

- [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) — how the layers fit together
- [`docs/LICENSE-MAP.md`](docs/LICENSE-MAP.md) — what is CLL, what is GPL, and why
- [`docs/PORTING-TO-FREEDOS.md`](docs/PORTING-TO-FREEDOS.md) — the real port plan
- [`docs/BUILDING.md`](docs/BUILDING.md) — build and image instructions
- [`docs/TRADEMARKS.md`](docs/TRADEMARKS.md) — names and attribution
- [`CONTRIBUTING.md`](CONTRIBUTING.md) — why pull requests cannot be merged
- [`SECURITY.md`](SECURITY.md) — private vulnerability reporting

## Contributing

**Pull requests cannot be accepted.** CLL-2.0 forbids publishing changed
versions, so a merged PR would be a license violation for everyone involved.
Issues and private security reports are welcome. See
[`CONTRIBUTING.md`](CONTRIBUTING.md).

## License

- FreeCAS layer: Canyon Lake Labs License 2.0 — see [`LICENSE`](LICENSE).
- FreeDOS layer: GNU GPL version 2 — see [`third-party/GPL-2.0.txt`](third-party/GPL-2.0.txt).

"FreeDOS" is the name of a separate project. Canyon Lake Labs is not affiliated
with or endorsed by the FreeDOS project.
