# NOTICE

FreeCAS — Free Compute Architectural System
Copyright (c) 2026 Canyon Lake Labs. All rights reserved except as expressly granted.

This repository contains material under **two different licenses**. They do not
overlap, and one does not change the other.

## 1. Canyon Lake Labs material (CLL-2.0)

The following are original works owned by Canyon Lake Labs and licensed under the
**Canyon Lake Labs License version 2.0** (see [`LICENSE`](LICENSE)):

| Path | What it is |
|---|---|
| `shell/` | The FreeCAS command shell, desktops, FCL language, and tools (Python) |
| `dos/` | FreeCAS++ core, DOS Graphics Engine, window manager, and apps (C++17) |
| `sdk/` | FreeCAS application SDK and samples |
| `drive/`, `drive_d/`, `drive_e/` | The default FreeCAS drive contents (C:, D:, E:) |
| `tests/` | FreeCAS test suite |
| `tools/` | FreeCAS maintenance scripts |
| `docs/` | FreeCAS documentation, except where a file says otherwise |
| `scripts/` | FreeCAS build and fetch scripts |
| `freedos/` | FreeCAS-specific FreeDOS configuration and launcher files |
| `index.html`, `Dockerfile`, `entrypoint.sh`, `Makefile` | FreeCAS packaging |

If a file in one of those paths carries a different notice, that notice controls
for that file.

## 2. Third-party material

FreeDOS and the other third-party components are **not** part of the CLL-licensed
Work. They are governed only by their own licenses. The main one is the **GNU
General Public License version 2 (GPLv2)**; its full text is in
[`third-party/GPL-2.0.txt`](third-party/GPL-2.0.txt).

FreeDOS source is not vendored in this repository by default. It is fetched into
`vendor/freedos/` by `scripts/fetch-freedos.sh`, and that directory is ignored by
git. See [`THIRD-PARTY.md`](THIRD-PARTY.md) for the component list, upstream
locations, and the exact licenses.

## 3. What this means in practice

- You can use, study, and redistribute the FreeDOS components under GPLv2,
  including commercially, and you can modify and redistribute them under GPLv2.
- You can use, study, and redistribute the **unmodified** CLL material only for
  personal, non-commercial purposes, with the complete source and this notice.
- You may not publish, host, or distribute a modified version of the CLL
  material.
- The two bodies of material are aggregated as separate programs. The CLL
  license does not apply to FreeDOS, and the GPLv2 does not apply to the CLL
  material.
- If you distribute a FreeCAS image, you must satisfy **both** licenses for the
  parts each one covers.

## 4. Attribution required when redistributing the Work

> FreeCAS — Free Compute Architectural System.
> Copyright (c) 2026 Canyon Lake Labs.
> Licensed under the Canyon Lake Labs License version 2.0.
> Full license: <https://github.com/discovore/FreeCAS/blob/main/LICENSE>
> This distribution is not endorsed by Canyon Lake Labs.

## 5. Trademarks

"FreeCAS" and "Canyon Lake Labs" are names of Canyon Lake Labs. "FreeDOS" is the
name of a separate project; Canyon Lake Labs is not affiliated with, endorsed by,
or sponsored by the FreeDOS project. See [`docs/TRADEMARKS.md`](docs/TRADEMARKS.md).

## 6. Security reports

Report vulnerabilities privately to <support@canyonlakelabs.com>. See
[`SECURITY.md`](SECURITY.md).
