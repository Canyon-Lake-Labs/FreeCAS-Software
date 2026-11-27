# FreeCAS native shell (DOS)

A small 16-bit DOS program that runs on the FreeDOS base and gives FreeCAS a
native prompt. This is milestone M0/M1 of
[`docs/PORTING-TO-FREEDOS.md`](../../docs/PORTING-TO-FREEDOS.md).

It is Canyon Lake Labs material (`LicenseRef-CLL-2.0`) and contains no FreeDOS
code. It calls DOS interrupts like any DOS program.

## Commands

| Command | What it does |
|---|---|
| `HELP` | list commands |
| `VER` | shell and DOS version |
| `CLS` | clear the screen |
| `ECHO text` | print text |
| `DIR [pattern]` | list files and directories |
| `CD [path]` | show or change directory |
| `TYPE file` | print a text file |
| `DATE` / `TIME` | show date / time |
| `ABOUT` | license and credits |
| `EXIT` | return to FreeCOM |

Line editing: backspace, `Esc` to clear, up/down for history, `Ctrl+C` to cancel.

## Build on Linux (cross-compile)

Install [OpenWatcom v2](https://github.com/open-watcom/open-watcom-v2) and point
`WATCOM` at it:

```sh
make WATCOM=/path/to/openwatcom
```

Output: `freecas.exe` (16-bit MZ, small memory model, 8086-compatible).

## Build on FreeDOS

Install OpenWatcom for DOS, then from this directory:

```bat
BUILD.BAT
```

## Put it on the FreeCAS base

```sh
./mkpayload.sh
```

This builds the binary and assembles:

```
build/payload/
└── FREECAS/
    └── BIN/
        └── FREECAS.EXE
```

Then, in the base repository:

```sh
make image FREECAS_PAYLOAD=/path/to/FreeCAS-Software/build/payload
```

The base boot script launches `C:\FREECAS\BIN\FREECAS.EXE` automatically.

## Limits

This is an early shell. It does not yet have the hosted shell's FCL language,
desktops, permissions, or registry. Those are later milestones. It does not
implement wildcard expansion, redirection, or pipes.

## License

Canyon Lake Labs License 2.0. See the repository `LICENSE`.
