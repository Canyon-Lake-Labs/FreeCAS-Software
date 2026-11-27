# License map

This document explains where the CLL-2.0 boundary is, why it is where it is, and
what happens if you move code across it.

## The short version

- **FreeDOS = GPLv2.** Always. You cannot relicense it.
- **Canyon Lake Labs code = CLL-2.0.** Always. You cannot relicense it either.
- They are distributed together as **separate programs**, which is aggregation,
  not a single derived work.

## Why the FreeCAS layer cannot be "based on FreeDOS" under one license

GPLv2 section 2 requires that any work derived from GPLv2 code be distributed
under GPLv2, with source and the same freedoms. A license that forbids
commercial use, forbids modified redistribution, and forbids AI use cannot be
applied to a derivative of FreeDOS. Doing so would be copyright infringement,
and the "no added restrictions" rule in GPLv2 section 6 makes the attempted
restriction void.

So the repo is deliberately split:

| Path | License | Derivative of FreeDOS? |
|---|---|---|
| `vendor/freedos/` (fetched, gitignored) | GPLv2 | yes — it *is* FreeDOS |
| `freedos/` configs and launcher | CLL-2.0 | no — our own text files |
| `shell/`, `dos/`, `sdk/`, `drive/`, `tests/`, `tools/`, `docs/` | CLL-2.0 | no — independent programs |
| `third-party/GPL-2.0.txt` | GPLv2 text | FSF license text |

The FreeCAS programs run *on* FreeDOS and call DOS interrupts, exactly as any DOS
application does. Calling an OS API does not make an application a derivative of
the OS. That is the same reason a proprietary DOS program can run on FreeDOS.

## The three things that would break the boundary

1. **Linking CLL code into GPL code.** If you compile FreeCAS sources into the
   FreeDOS kernel, into FreeCOM, or into a GPL library, the combined binary is a
   derivative and must be GPLv2. Keep them as separate executables.
2. **Copying FreeDOS code into `shell/` or `dos/`.** Any copied GPL code carries
   GPLv2 into that file and, depending on how it is combined, into the program.
3. **Relicensing either side.** You cannot put CLL-2.0 on FreeDOS, and you cannot
   put GPLv2 on Canyon Lake Labs code (except by a written decision from Canyon
   Lake Labs, which would apply to that code only).

## Distribution checklist

If you ship a FreeCAS image, disk, or download:

- [ ] FreeDOS binaries are accompanied by their complete corresponding source, or
      a written three-year offer.
- [ ] `third-party/GPL-2.0.txt` is included.
- [ ] All FreeDOS copyright and license notices are intact.
- [ ] `LICENSE`, `NOTICE.md`, and `third-party/` are included.
- [ ] The CLL material is unmodified (or you are not distributing it at all).
- [ ] No CLL-2.0 term is presented as applying to FreeDOS.
- [ ] You are not charging for the CLL material.
- [ ] No AI indexing, scraping, or training is enabled on the CLL material.

## Adding files

- New original code: add the header `SPDX-License-Identifier: LicenseRef-CLL-2.0`
  and the Canyon Lake Labs copyright line, and add the path to `NOTICE.md`.
- New third-party code: add its license text to `third-party/`, add a row to
  `THIRD-PARTY.md`, and update this document.
- Never add a file that combines CLL and GPL code in one translation unit.

## If you want a different arrangement

Only Canyon Lake Labs can grant an exception, and only in writing:
<support@canyonlakelabs.com>. A separate commercial license can cover the CLL
material. It cannot cover FreeDOS, because that is not ours to license.
