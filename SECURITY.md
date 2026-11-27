# Security policy

## Reporting a vulnerability

Email <support@canyonlakelabs.com> with:

- the version or commit,
- the component (`shell/`, `dos/`, the container, …),
- reproduction steps or a proof of concept,
- the impact you believe it has.

Do not open a public issue for a vulnerability. Do not publish details, a writeup,
or a proof of concept without our prior written permission, except where the law
requires you to disclose.

CLL-2.0 section 5(h) prohibits publishing security assessments without our written
consent. Private reports are expressly allowed and encouraged.

## What to expect

- Acknowledgement within 5 business days.
- An initial assessment within 15 business days.
- Credit in the fix notes if you want it and if disclosure is agreed.

This is a small project; these are targets, not contractual commitments.

## Scope

In scope:

- the FreeCAS shell (`shell/`)
- the FreeCAS++ desktop (`dos/`)
- the container image and entrypoint
- the scripts in this repository

Out of scope for us:

- the FreeDOS base, its configuration, and its image builder — those are in the
  separate repository <https://github.com/Canyon-Lake-Labs/FreeCAS>, under GPLv2
- vulnerabilities in FreeDOS itself — report those to the FreeDOS project
  (<https://www.freedos.org/>)
- vulnerabilities in Debian packages, X11, or other third-party components —
  report them upstream
- the hosted demo's hosting provider or Cloudflare configuration

## Safe harbor

We will not pursue legal action for good-faith security research that:

- stays within the scope above,
- does not access data that is not yours,
- does not degrade service for others,
- is reported privately and given reasonable time to fix.

This safe harbor does not change the license. It is a statement about how we will
respond to reports, not a grant of rights.

## Known limitations (not vulnerabilities)

- The Python shell's permission checks are policy, not a sandbox. Code you run has
  the process's filesystem access. This is documented in `README.md` and
  `docs/ARCHITECTURE.md`.
- The container ships noVNC without a password. Put an authenticating proxy in
  front of it before exposing it.
