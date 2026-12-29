# DriftWood

An on-screen keyboard for KDE Plasma on Wayland that types like Android's
AOSP keyboard: AOSP's layout and feel, and AOSP's own suggestion and
autocorrect engine (LatinIME's C++ core) with its dictionaries, including
Norwegian.

Made for touchscreen Linux devices first, the Surface Pro X with the
[Surface Pro X Fedora kit](https://github.com/Aurora-StFM/surface-pro-x-fedora)
and the bowshock images in particular.

**Status:** the typing engine works (step 1 of the plan); the keyboard
itself comes next. See [docs/Research.md](docs/Research.md) for the
background and the plan.

## Trying the engine

On Fedora:

```bash
sudo dnf install cmake gcc-c++ make libicu-devel zlib-devel
cmake -S . -B build && cmake --build build -j$(nproc)
ctest --test-dir build --output-on-failure
build/engine/driftwood-suggest --layout nb build/dictionaries/main_nb.dict fprdi kjore datamskin
```

`driftwood-suggest` types each word on a simulated keyboard and prints the
suggestions; `->` marks a word that would be auto-corrected:

```
fprdi: -> fordi(507247) forbi(40159) fordel(433) ...
kjore: -> kjøre(1738256) kjører(351858) kjørte(345194) ...
```

The build makes Norwegian Bokmål, US English and British English
dictionaries (`build/dictionaries/main_*.dict`) from AOSP's word lists with
`driftwood-mkdict`.

## Layout

```
engine/latinime/   AOSP LatinIME's C++ engine, vendored (Apache-2.0, see UPSTREAM.md)
engine/compat/     stand-ins for Java pieces (jni.h types, logging)
engine/include/    DriftWood's engine API (driftwood/engine.h)
engine/src/        the API's implementation and the dictionary builder
engine/tools/      driftwood-suggest, driftwood-mkdict
engine/tests/      engine test (ctest)
dictionaries/      AOSP word lists, built into dictionaries at build time
```

DriftWood is GPL-3.0-or-later; the vendored LatinIME engine and word lists
keep their Apache-2.0 licence.

## How it will work

- KWin starts DriftWood as its input method (System Settings → Keyboard →
  Virtual Keyboard), and they talk over the input-method-v1 Wayland
  protocol, like Plasma's own keyboard.
- The keyboard is Qt 6/QML. The engine is LatinIME's native code with a
  small C++ API instead of Android's Java bindings.
- Swipe typing isn't part of open AOSP (it needs Google's library), so it
  isn't planned for the first versions.
