# DriftWood

An on-screen keyboard for KDE Plasma on Wayland that types like Android's
AOSP keyboard: AOSP's layout and feel, and AOSP's own suggestion and
autocorrect engine (LatinIME's C++ core) with its dictionaries, including
Norwegian.

Made for touchscreen Linux devices first, the Surface Pro X with the
[Surface Pro X Fedora kit](https://github.com/Aurora-StFM/surface-pro-x-fedora)
and the bowshock images in particular.

**Status:** planning. Nothing to install yet. See
[docs/Research.md](docs/Research.md) for what was checked and the plan.

## How it will work

- KWin starts DriftWood as its input method (System Settings → Keyboard →
  Virtual Keyboard), and they talk over the input-method-v1 Wayland
  protocol, like Plasma's own keyboard.
- The keyboard is Qt 6/QML. The engine is LatinIME's native code with a
  small C++ API instead of Android's Java bindings.
- Swipe typing isn't part of open AOSP (it needs Google's library), so it
  isn't planned for the first versions.
