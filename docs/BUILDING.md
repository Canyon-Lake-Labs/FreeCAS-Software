# Building (userland)

## Hosted shell

```sh
cd shell
python3 freecas.py
```

Requires Python 3.10+ and `readline`. The Tk desktops (`DESK98`, `CAS`) need
`python3-tk` and a display.

Drive roots:

```sh
export FREECAS_ROOT=$PWD/../drive
export FREECAS_ROOT_D=$PWD/../drive_d
export FREECAS_ROOT_E=$PWD/../drive_e
```

## C++ desktop

```sh
cmake -S dos -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)" --target dos dos_tests
./build/dos_tests
```

Dependencies (Debian/Ubuntu):

```sh
sudo apt-get install build-essential cmake pkg-config \
  libx11-dev libxext-dev libfreetype-dev libpng-dev zlib1g-dev libssl-dev
```

Run:

```sh
./build/dos --size 1280x800
./build/dos --headless --frames 60 --screenshot shot.png
```

## Container

```sh
docker build -t freecas-software .
docker run -d --name freecas --cap-drop ALL --security-opt no-new-privileges \
  -p 127.0.0.1:6080:6080 \
  -v "$PWD/drive:/drive" -v "$PWD/drive_d:/drive_d" -v "$PWD/drive_e:/drive_e" \
  -e FREECAS_ROOT_D=/drive_d -e FREECAS_ROOT_E=/drive_e freecas-software
```

`FREECAS_BOOT=classic` (default) starts the Python shell; `FREECAS_BOOT=modern`
starts the C++ desktop.

Do not expose the VNC port directly. Put an authenticating proxy in front of it,
or set a VNC password.

## Tests

```sh
python3 -m unittest discover -s tests -v
```

## DOS build

The native text-mode shell lives in [`../dos/native/`](../dos/native/). It is a
16-bit DOS program built with OpenWatcom.

```sh
make native WATCOM=/path/to/openwatcom   # build dos/native/freecas.exe
make payload                             # build + assemble build/payload
```

`build/payload` has the layout the base expects:

```
build/payload/
└── FREECAS/
    └── BIN/
        └── FREECAS.EXE
```

Combine it with the base in the separate repository:

```sh
git clone https://github.com/Canyon-Lake-Labs/FreeCAS
cd FreeCAS
make image FREECAS_PAYLOAD=/path/to/FreeCAS-Software/build/payload
```

That builds `build/freecas-base.img` with FreeDOS plus your binary, and the base
boot script launches `FREECAS.EXE` automatically.

The graphical desktop still needs a VESA presenter; see
[`PORTING-TO-FREEDOS.md`](PORTING-TO-FREEDOS.md).

## Troubleshooting

- **`ModuleNotFoundError: freecas`** — run from `shell/`, or add `shell/` to
  `PYTHONPATH`.
- **Tk fails to start** — install `python3-tk`; in the container, Xvfb provides
  the display.
- **CMake cannot find X11** — install `libx11-dev libxext-dev` and re-run CMake.
