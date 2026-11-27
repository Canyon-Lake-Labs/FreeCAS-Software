# Licensing — two licenses, two scopes

FreeCAS is not licensed under one license. It cannot be. It contains two kinds of
material, and each keeps its own license.

| | Canyon Lake Labs material | FreeDOS material |
|---|---|---|
| **Files** | `shell/`, `dos/`, `sdk/`, `drive/`, `drive_d/`, `drive_e/`, `docs/`, `scripts/`, `freedos/`, `tests/`, `tools/` | `vendor/freedos/` (fetched at build time), FreeDOS binaries inside `build/freecas.img` |
| **License** | Canyon Lake Labs License 2.0 — [`LICENSE`](LICENSE) | GNU GPL version 2 — [`third-party/GPL-2.0.txt`](third-party/GPL-2.0.txt) |
| **Commercial use** | Not allowed | Allowed |
| **Modify and publish** | Not allowed | Allowed |
| **AI / ML use** | Not allowed | Not restricted by GPLv2 |
| **Who owns it** | Canyon Lake Labs | FreeDOS project and upstream authors |
| **Can Canyon Lake Labs relicense it?** | Yes | **No** |

## Why FreeDOS cannot be put under CLL-2.0

GPLv2 sections 2 and 6 say that a work derived from GPLv2 code must be
distributed under GPLv2, with the same freedoms, and that you may not add
restrictions. CLL-2.0 forbids commercial use, forbids publishing modified
versions, and forbids AI use. Those restrictions cannot be applied to FreeDOS.
Trying would be copyright infringement, and the added restrictions would be void.

So "FreeDOS base is GPLv2, my software is CLL-2.0" is not a compromise. It is the
only lawful arrangement.

## Why your code can still be CLL-2.0

Your code is **not a derivative of FreeDOS**. It is a separate program that runs
on FreeDOS and calls DOS interrupts — the same way any DOS application runs on
any DOS. That is *aggregation* (two separate programs shipped together), not
*derivation* (one work built from another's code).

The line is crossed only if you:

- copy FreeDOS code into `shell/` or `dos/`,
- link CLL code into `KERNEL.SYS` or `COMMAND.COM`, or
- modify FreeDOS and try to ship the modification under CLL-2.0.

Any of those makes the combined work GPLv2. Don't do them.

## When you publish an image

Both licenses apply to different parts of the same download:

- **FreeDOS parts** — provide the GPLv2 text, keep the notices, and provide the
  corresponding source (or a valid written offer). Users may use, modify, and
  redistribute these parts, including commercially.
- **CLL parts** — include `LICENSE` and `NOTICE.md`, keep them unmodified, and do
  not charge for them.

You can satisfy both at once. You cannot use one to cancel the other.

## If you want one license for everything

The only lawful single-license option is **GPLv2 for the whole project** — which
means dropping CLL-2.0 for the FreeCAS layer. The other option is to stop using
FreeDOS and ship your own base. There is no third option that puts CLL-2.0 on
FreeDOS.

## Files that state this

- [`NOTICE.md`](NOTICE.md) — the file-by-file ownership map
- [`THIRD-PARTY.md`](THIRD-PARTY.md) — every third-party component and its license
- [`docs/LICENSE-MAP.md`](docs/LICENSE-MAP.md) — the reasoning for developers
- [`third-party/README.md`](third-party/README.md) — the license-text index

This document is a plain-language explanation, not legal advice. Have counsel
review it before you rely on it.
