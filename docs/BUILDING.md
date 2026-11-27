# Building

## Hosted build (what works today)

### Shell

```sh
cd shell
python3 freecas.py
```

Requires Python 3.10+ and `readline`. The Tk desktops (`DESK98`, `CAS`) need
`python3-tk` and a display.

Set the drive roots if you do not want the defaults:

```sh
export FREECAS_ROOT=$PWD/../drive
export FREECAS_ROOT_D=$PWD/../drive_d
export FREECAS_ROOT_E=$PWD/../drive_e
```

### C++ desktop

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

### Container

```sh
docker build -t freecas .
docker run -d --name freecas --cap-drop ALL --security-opt no-new-privileges \
  -p 127.0.0.1:6080:6080 \
  -v "$PWD/drive:/drive" -v "$PWD/drive_d:/drive_d" -v "$PWD/drive_e:/drive_e" \
  -e FREECAS_ROOT_D=/drive_d -e FREECAS_ROOT_E=/drive_e freecas
```

`FREECAS_BOOT=classic` (default) starts the Python shell; `FREECAS_BOOT=modern`
starts the C++ desktop.

Do not expose the VNC port directly. Put an authenticating proxy in front of it,
or set a VNC password.

### Tests

```sh
python3 -m unittest discover -s tests -v
```

## FreeDOS build (scaffold)

This part is **not finished**. See `PORTING-TO-FREEDOS.md`.

### Fetch the FreeDOS sources

```sh
./scripts/fetch-freedos.sh
```

This clones:

- `https://github.com/FDOS/kernel` at tag `ke2046`
- `https://github.com/FDOS/freecom` at `master`

into `vendor/freedos/`, which is gitignored. The resolved commit hashes are
written to `vendor/freedos/VERSIONS.txt` so a build can be reproduced.

### Build the image

```sh
./scripts/mkimage.sh
```

Requires `mtools`, `dosfstools`, and `qemu-system-i386` (optional, for testing).

The script builds a FAT16 image containing:

- FreeDOS boot sector and `KERNEL.SYS`
- `COMMAND.COM` (FreeCOM)
- the FreeCAS `FDCONFIG.SYS` and `AUTOEXEC.BAT` from `freedos/`
- the `drive/` tree as `C:`

Until the DOS port is done, the image boots to FreeCOM and prints a notice. It
does **not** start the desktop.

### Test the image

```sh
qemu-system-i386 -drive file=build/freecas.img,format=raw -boot c
```

Or open the image in DOSBox-X.

### Pinning

- Kernel: `ke2046`
- FreeCOM: `master` (pin a commit once the DOS shell work starts)
- DJGPP: record the exact version in this file when you add the toolchain

## Reproducibility and GPL compliance

If you distribute an image with FreeDOS binaries, you must ship the corresponding
source for those exact binaries. `vendor/freedos/VERSIONS.txt` records what was
used; keep it with the image, or keep the image's source offer with it.

## Troubleshooting

- **`ModuleNotFoundError: freecas`** — run from `shell/`, or add `shell/` to
  `PYTHONPATH`.
- **Tk fails to start** — install `python3-tk`; in the container, the display is
  provided by Xvfb.
- **CMake cannot find X11** — install `libx11-dev libxext-dev` and re-run CMake.
- **`mkimage.sh` fails on `mcopy`** — install `mtools`.
