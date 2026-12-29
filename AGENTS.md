# AGENTS.md

Guidance for AI coding agents (and humans) working on DriftWood.

## What this is

An on-screen keyboard for KDE Plasma (Wayland) with AOSP LatinIME's layout,
feel and C++ suggestion engine. [docs/Research.md](docs/Research.md) has the
background and the plan; keep it current when facts change.

## Facts to keep in mind

- KWin runs one input method, over input-method-unstable-v1 (plus
  input-panel-v1 for the window and KWin's fake-input for modifier keys).
  plasma-keyboard (`invent.kde.org/plasma/plasma-keyboard`) is the reference
  implementation; it is GPL, so code taken from it needs a GPL-compatible
  licence here.
- LatinIME's engine (`native/jni/src`) is Apache-2.0 and builds on the host
  with `-DHOST_TOOL`; only a few constructors and the result output use JNI.
  Keep changes to the upstream files small and in separate commits, so the
  engine can be updated from LatinIME later.
- Open AOSP has no gesture (swipe) recogniser.

## You can't test here

The keyboard only runs in a Plasma Wayland session on the maintainer's
Surface Pro X. Test what doesn't need it (the engine, with a command-line
tool and unit tests; QML with `qmllint`) and hand over exact commands.

## Conventions

- Author commits as the maintainer:
  `Aurora-StFM <84717132+Aurora-StFM@users.noreply.github.com>`, with a
  `Co-Authored-By:` trailer for the agent. Push directly to `main`.
- Short imperative subject; the body explains why.

## Working with the maintainer

The maintainer is learning through this project: explain what a change does
and why, give exact copy-paste commands, deliver scripts as files.
