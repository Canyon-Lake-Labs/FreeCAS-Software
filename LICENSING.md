# Licensing — two repositories, two licenses

FreeCAS is split into two repositories on purpose. Each holds one kind of
material, under one license. They are combined by shipping two separate programs
together, not by merging their code.

| | This repository (`FreeCAS-Software`) | Base repository (`FreeCAS`) |
|---|---|---|
| **URL** | <https://github.com/Canyon-Lake-Labs/FreeCAS-Software> | <https://github.com/Canyon-Lake-Labs/FreeCAS> |
| **Contains** | shell, desktops, SDK, drives, docs | FreeDOS, boot config, image builder |
| **License** | CLL-2.0 — [`LICENSE`](LICENSE) | GPLv2 — [`LICENSE`](https://github.com/Canyon-Lake-Labs/FreeCAS/blob/main/LICENSE) |
| **FreeDOS code inside** | none | yes |
| **Canyon Lake Labs code inside** | all of it | none |
| **Commercial use** | not allowed | allowed |
| **Publish modified versions** | not allowed | allowed |
| **AI / ML use** | not allowed | not restricted by GPLv2 |

## Why they are separate

GPLv2 sections 2 and 6 require that a work derived from GPLv2 code stay GPLv2 and
carry no extra restrictions. CLL-2.0 bans commercial use, published
modifications, and AI use. Those terms cannot attach to FreeDOS.

Splitting the repositories makes the boundary physical: this repo has no FreeDOS
code, and the base repo has no userland code. The combined image is **aggregation**
of two separate programs, which both licenses allow.

## What CLL-2.0 covers here

Every original file in this repository: `shell/`, `dos/`, `sdk/`, `drive/`,
`drive_d/`, `drive_e/`, `tests/`, `tools/`, `docs/`, the Docker packaging, and the
documentation. See [`NOTICE.md`](NOTICE.md).

What you may do:

- Run and study it for personal, non-commercial use.
- Redistribute an exact, unmodified copy for free, with the source and this
  license.
- Modify it privately, on your own devices.

What you may not do:

- Use it commercially, in any organization, including evaluation.
- Publish, host, or distribute a modified version, a patch, or a fork.
- Use it for AI/ML training, datasets, embeddings, or agents.
- Rebrand it or relicense it.

## What GPLv2 covers in the base repo

FreeDOS, its kernel, FreeCOM, the utilities, and the base configuration. You may
use, modify, and redistribute those, including commercially, under GPLv2.

## How they combine at runtime

The base launches `C:\FREECAS\BIN\FREECAS.EXE` if it exists. That is the entire
interface. The userland calls DOS interrupts like any DOS program; it is not
linked into FreeDOS.

Do not:

- copy FreeDOS code into this repository,
- link this code into `KERNEL.SYS` or `COMMAND.COM`,
- put CLL-2.0 terms on anything in the base repository.

Any of those breaks the boundary and makes the combined work GPLv2.

## If you want one license for everything

The only lawful single-license option is **GPLv2 for both repositories** — which
means dropping CLL-2.0 for this userland. The other option is a non-FreeDOS base.
There is no arrangement where CLL-2.0 covers FreeDOS.

## Files that state this

- [`NOTICE.md`](NOTICE.md) — ownership of this repository
- [`THIRD-PARTY.md`](THIRD-PARTY.md) — build/runtime dependencies
- [`docs/TRADEMARKS.md`](docs/TRADEMARKS.md) — names and attribution
- Base repo: <https://github.com/Canyon-Lake-Labs/FreeCAS/blob/main/NOTICE.md>

This is a plain-language explanation, not legal advice. Have counsel review it
before relying on it.
