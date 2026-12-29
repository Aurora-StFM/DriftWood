// SPDX-License-Identifier: GPL-3.0-or-later
//
// Keys for terminal mode: Linux key codes (what KWin's fake-input takes,
// like a real keyboard) and X keysyms (the fallback through input-method-v1,
// which can't carry modifiers). Character keys use the US positions; the
// letters are in the same place on Norwegian keyboards.

#pragma once

#include <QString>

#include <linux/input-event-codes.h>

namespace driftwood::keys {

struct NamedKey {
    const char *name;
    int code;
    unsigned keysym;
};

inline constexpr NamedKey kNamed[] = {
    {"Esc", KEY_ESC, 0xff1b},         {"Tab", KEY_TAB, 0xff09},         {"Backspace", KEY_BACKSPACE, 0xff08},
    {"Enter", KEY_ENTER, 0xff0d},     {"Space", KEY_SPACE, 0x0020},     {"Ins", KEY_INSERT, 0xff63},
    {"Del", KEY_DELETE, 0xffff},      {"Home", KEY_HOME, 0xff50},       {"End", KEY_END, 0xff57},
    {"PgUp", KEY_PAGEUP, 0xff55},     {"PgDn", KEY_PAGEDOWN, 0xff56},   {"Up", KEY_UP, 0xff52},
    {"Down", KEY_DOWN, 0xff54},       {"Left", KEY_LEFT, 0xff51},       {"Right", KEY_RIGHT, 0xff53},
    {"F1", KEY_F1, 0xffbe},           {"F2", KEY_F2, 0xffbf},           {"F3", KEY_F3, 0xffc0},
    {"F4", KEY_F4, 0xffc1},           {"F5", KEY_F5, 0xffc2},           {"F6", KEY_F6, 0xffc3},
    {"F7", KEY_F7, 0xffc4},           {"F8", KEY_F8, 0xffc5},           {"F9", KEY_F9, 0xffc6},
    {"F10", KEY_F10, 0xffc7},         {"F11", KEY_F11, 0xffc8},         {"F12", KEY_F12, 0xffc9},
};

inline const NamedKey *named(const QString &name)
{
    for (const auto &k : kNamed) {
        if (name == QLatin1String(k.name)) {
            return &k;
        }
    }
    return nullptr;
}

// The key a US keyboard types the character with (unshifted), or 0.
inline int codeForChar(QChar c)
{
    static constexpr int letters[] = {KEY_A, KEY_B, KEY_C, KEY_D, KEY_E, KEY_F, KEY_G, KEY_H, KEY_I,
                                      KEY_J, KEY_K, KEY_L, KEY_M, KEY_N, KEY_O, KEY_P, KEY_Q, KEY_R,
                                      KEY_S, KEY_T, KEY_U, KEY_V, KEY_W, KEY_X, KEY_Y, KEY_Z};
    static constexpr int digits[] = {KEY_0, KEY_1, KEY_2, KEY_3, KEY_4, KEY_5, KEY_6, KEY_7, KEY_8, KEY_9};
    const char16_t u = c.toLower().unicode();
    if (u >= u'a' && u <= u'z') {
        return letters[u - u'a'];
    }
    if (u >= u'0' && u <= u'9') {
        return digits[u - u'0'];
    }
    switch (u) {
    case u'`': return KEY_GRAVE;
    case u'-': return KEY_MINUS;
    case u'=': return KEY_EQUAL;
    case u'[': return KEY_LEFTBRACE;
    case u']': return KEY_RIGHTBRACE;
    case u'\\': return KEY_BACKSLASH;
    case u';': return KEY_SEMICOLON;
    case u'\'': return KEY_APOSTROPHE;
    case u',': return KEY_COMMA;
    case u'.': return KEY_DOT;
    case u'/': return KEY_SLASH;
    case u' ': return KEY_SPACE;
    default: return 0;
    }
}

} // namespace driftwood::keys
