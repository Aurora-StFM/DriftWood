# DriftWood

An on-screen keyboard for KDE Plasma on Wayland that types like Android's
AOSP keyboard: AOSP's layout and feel, and AOSP's own suggestion and
autocorrect engine (LatinIME's C++ core) with its dictionaries, including
Norwegian.

Made for touchscreen Linux devices first, the Surface Pro X with the
[Surface Pro X Fedora kit](https://github.com/Aurora-StFM/surface-pro-x-fedora)
and the bowshock images in particular.

**Status:** first version of the keyboard, working on the maintainer's
Surface Pro X (Plasma, Fedora): typing with suggestions and autocorrect,
split mode and terminal mode. See
[docs/Research.md](docs/Research.md) for the background and the plan.

![DriftWood in Breeze light](docs/screenshot-light.png)

![Terminal mode](docs/screenshot-terminal.png)

## What it does

- AOSP's tablet layout for Norwegian (with å, ø, æ) and English, symbol
  pages, a small emoji page.
- The word you type is underlined while the strip shows suggestions; space
  or punctuation applies the autocorrection (in blue), and backspace right
  after puts back what you typed.
- Types in all your languages at once (on by default): Norwegian and
  English words both get suggestions and corrections without switching.
  A word that is right in one language is never "corrected" into the
  other (og stays og), and when both offer something, the language of
  the last words wins. The space bar shows "Norsk · English"; the globe
  picks the main language, which sets the key layout.
- Long-press a key for accents (and the top row's digits); slide to pick.
- Capitals at the start of sentences, double-tap shift for caps lock, two
  quick spaces type ". ", hold backspace to repeat.
- No suggestions in password, number, address and terminal fields; number
  fields open the symbol page.
- Split keyboard in landscape (T|Y, G|H, B|N, space bar on both sides),
  whole in portrait; a chin under the bottom row.
- Terminal mode (the terminal button in the strip): a full tenkeyless
  keyboard with Esc, F1–F12, Tab, arrows, Home/End/PgUp/PgDn, Ins/Del and
  sticky Ctrl, Alt, Meta and Shift (tap for the next key, double-tap to
  lock). Characters are typed as text, so they come out right whatever
  keyboard layout Plasma uses; combinations like Ctrl+C go through KWin's
  fake-input as real key presses. Fields that say they are terminals
  (GTK/VTE terminals do) switch to it by themselves; the button pins it on
  or off.
- Settings (the gear): autocorrect, capitals, suggestions, double-space
  period, typing in all languages at once, split keyboard, terminal mode
  in terminals, and languages. The globe (or a long press on space) switches
  language. Colours follow the Plasma colour scheme and accent.

## Installing on Plasma (Fedora)

```bash
sudo dnf install cmake gcc-c++ make libicu-devel zlib-devel qt6-qtbase-devel qt6-qtbase-private-devel \
    qt6-qtdeclarative-devel qt6-qtwayland-devel qt6-qtsvg wayland-devel wayland-protocols-devel plasma-wayland-protocols-devel libxkbcommon-devel
cmake -S . -B build && cmake --build build -j$(nproc)
build/app/driftwood-keyboard --preview      # try it in a window first
sudo cmake --install build                  # into /usr/local
```

Then choose **DriftWood** in System Settings → Keyboard → Virtual Keyboard.
KWin starts it; it appears when a text field gets focus (by touch, if
KWin is set to show the keyboard for touch only). To remove it, choose
another keyboard there and run `sudo xargs rm < build/install_manifest.txt`.

Settings are kept in `~/.config/driftwood/keyboard.conf`. To see what the
keyboard does, run `journalctl --user -b | grep -i driftwood`.

## Trying the engine

After building:

```bash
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
app/src/           the keyboard: controller (typing logic), text sinks, startup
app/src/wayland/   input-method-v1 and the input panel role (adapted from plasma-keyboard)
app/qml/           the keyboard's look: layouts, keys, strip, popups, settings
app/tests/         typing behaviour tests (ctest)
```

DriftWood is GPL-3.0-or-later; the vendored LatinIME engine and word lists
keep their Apache-2.0 licence. The Wayland files in `app/src/wayland/` are
adapted from KDE's plasma-keyboard and keep their LGPL licences.

## How it works

- KWin starts DriftWood as its input method (System Settings → Keyboard →
  Virtual Keyboard), and they talk over the input-method-v1 Wayland
  protocol, like Plasma's own keyboard.
- The keyboard is Qt 6/QML. The engine is LatinIME's native code with a
  small C++ API instead of Android's Java bindings.
- Apps without text-input (X11 apps) only get key presses from KWin, so
  there the word is typed straight away and corrections replace it with
  backspaces.
- Swipe typing isn't part of open AOSP (it needs Google's library), so it
  isn't planned for the first versions.
