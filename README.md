# FreeCAS Software

The userland for **FreeCAS** (Free Compute Architectural System): the command
shell, three desktops, the FCL language, the app SDK, and the default `C:`/`D:`/`E:`
drives.

> **Base OS:** [FreeCAS](https://github.com/Canyon-Lake-Labs/FreeCAS) — FreeDOS 1.4, GPLv2.
> **This repository:** Canyon Lake Labs License 2.0 (CLL-2.0) — source-available,
> not open source. See [`LICENSING.md`](LICENSING.md).

## Status

| Part | State |
|---|---|
| Shell, `DESK98`, `CAS`, `TUI`, FCL, SDK | Working. Runs today in the hosted environment. |
| FreeCAS++ desktop (`dos/`) | Working. Builds with CMake, renders on the CPU. |
| Native DOS desktop (`dos/desktop/`) | **Working.** VGA 640×480, window manager, Program Manager, apps. |
| Native DOS text shell (`dos/native/`) | **Working.** `FCSHELL.EXE`, boots on the FreeDOS base. |
| FreeDOS base | **Separate repository.** This repo contains no FreeDOS code. |

![FreeCAS Desktop on FreeDOS](docs/freecas-desktop.png)

*The native `FREECAS.EXE` desktop on the FreeDOS base (QEMU).*

![Notepad open](docs/freecas-notepad.png)

*Notepad, opened from Program Manager, with the window manager and status bar.*

![FreeCAS Software 0.1 running on FreeDOS](docs/freecas-dos-shell.png)

*The native `FREECAS.EXE` running on the FreeDOS base (QEMU): `VER`, `CD BIN`,
`DIR`.*

## How the two repositories fit

```
Canyon-Lake-Labs/FreeCAS       Canyon-Lake-Labs/FreeCAS-Software  (this repo)
├── FreeDOS 1.4   GPLv2        ├── shell/    Python shell + desktops
├── FDCONFIG.SYS               ├── dos/      C++ desktop
├── FDAUTO.BAT                 ├── sdk/      app SDK
└── image builder              ├── drive/    C:/D:/E: contents
                               └── docs/
          │                              │
          └──────── combined image ──────┘
                (separate programs, two licenses)
```

The base looks for exactly one path at boot: `C:\FREECAS\BIN\FREECAS.EXE`. Build
the userland, drop it there, and the base launches it. Neither repository vendors
the other.

## Layout

```
FreeCAS-Software/
├── LICENSE                  CLL-2.0
├── LICENSE-CLL-1.0.md       archived v1
├── LICENSING.md             how this repo relates to the GPL base
├── NOTICE.md                ownership and attribution
├── THIRD-PARTY.md           build/runtime dependencies
├── shell/                   shell, DESK98, CAS, TUI, FCL, tools (Python)
├── dos/                     FreeCAS++ core, DGE renderer, WM, apps (C++17)
│   ├── desktop/             VGA mode 12h desktop (OpenWatcom)
│   └── native/              text shell (OpenWatcom)
├── sdk/                     app SDK and samples
├── drive/                   C: drive (drive_d/ = D:, drive_e/ = E:)
├── tests/                   Python test suite
├── docs/                    architecture, building, porting, trademarks
├── Dockerfile               hosted container (Xvfb + noVNC)
└── entrypoint.sh
```

## Run the shell

```sh
cd shell
python3 freecas.py
```

The prompt is `C:\FREECAS>`. Type `HELP`.

- `DESK98` — Windows 98-style desktop
- `CAS` — Windows 3.1-style desktop
- `TUI` — text-mode two-pane file manager
- `FCLRUN`, `FCLBUILD`, `FCLDEBUG` — the FCL language

## Run the container

```sh
docker build -t freecas-software .
docker run -d --name freecas --cap-drop ALL --security-opt no-new-privileges \
  -p 127.0.0.1:6080:6080 \
  -v "$PWD/drive:/drive" -v "$PWD/drive_d:/drive_d" -v "$PWD/drive_e:/drive_e" \
  -e FREECAS_ROOT_D=/drive_d -e FREECAS_ROOT_E=/drive_e freecas-software
```

Open <http://127.0.0.1:6080>. `FREECAS_BOOT=classic` (default) starts the Python
shell; `FREECAS_BOOT=modern` starts the C++ desktop.

## Build the C++ desktop

```sh
cmake -S dos -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)" --target dos dos_tests
./build/dos_tests
./build/dos --size 1280x800
```

Needs X11, Xext, FreeType, libpng, zlib, OpenSSL, and a C++17 compiler.

## Put it on the FreeDOS base

The native desktop and text shell live in `dos/desktop/` and `dos/native/`:

```sh
make payload          # builds FREECAS.EXE and FCSHELL.EXE, assembles build/payload
```

Then, in the base repository:

```sh
make image FREECAS_PAYLOAD=/path/to/FreeCAS-Software/build/payload
```

The base launches `C:\FREECAS\BIN\FREECAS.EXE` automatically. `FCSHELL.EXE` is
the text-mode fallback. See [`dos/desktop/README.md`](dos/desktop/README.md)
and [`dos/native/README.md`](dos/native/README.md).

## Tests

```sh
python3 -m unittest discover -s tests -v
```

## Documentation

- [`LICENSING.md`](LICENSING.md) — two repositories, two licenses
- [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) — how the userland is built
- [`docs/BUILDING.md`](docs/BUILDING.md) — hosted and DOS build instructions
- [`docs/PORTING-TO-FREEDOS.md`](docs/PORTING-TO-FREEDOS.md) — the native DOS port
- [`docs/TRADEMARKS.md`](docs/TRADEMARKS.md) — names and attribution
- [`CONTRIBUTING.md`](CONTRIBUTING.md) — why pull requests cannot be merged
- [`SECURITY.md`](SECURITY.md) — private vulnerability reporting

## Contributing

**Pull requests cannot be accepted.** CLL-2.0 forbids publishing changed versions,
so a merged PR would be a license violation. Issues and private security reports
are welcome.

## License

Canyon Lake Labs License 2.0 — [`LICENSE`](LICENSE). Not an open source license.
The FreeDOS base is a separate project under GPLv2.
