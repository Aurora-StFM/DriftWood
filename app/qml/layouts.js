// SPDX-License-Identifier: GPL-3.0-or-later
//
// Key layouts, AOSP's tablet arrangement. Each row is a list of keys; u is
// the width in key units (a letter is 1). Key types:
//   char   types c (with a digit hint for the top row)
//   gap    empty space
//   backspace, enter, shift, space, emoji, hide, lang
//   page   switches to the page in "to", labelled "label"
//   split  where the row splits in split mode (left half | right half)
// In split mode the space bar is two keys, one per half; otherwise the
// split marker is dropped and the halves of the space bar join up.
.pragma library

var topHints = { q: "1", w: "2", e: "3", r: "4", t: "5", y: "6", u: "7", i: "8", o: "9", p: "0" };

function chars(s) {
    var keys = [];
    var list = Array.from(s);
    for (var i = 0; i < list.length; ++i) {
        var c = list[i];
        keys.push({ t: "char", c: c, u: 1, hint: topHints[c] || "" });
    }
    return keys;
}

function gap(u) { return { t: "gap", u: u }; }
function key(t, u, extra) {
    var k = { t: t, u: u };
    for (var name in extra) k[name] = extra[name];
    return k;
}
function page(to, label, u) { return { t: "page", to: to, label: label, u: u }; }
var split = { t: "split", u: 0 };

// Splits a row after the first n characters of a string of keys.
function halves(s, n) {
    return chars(s.slice(0, n)).concat([split], chars(s.slice(n)));
}

function bottomRow(pageKey, spaceUnits) {
    return [pageKey, key("emoji", 1), { t: "char", c: ",", u: 1 }, key("space", spaceUnits / 2), split,
            key("space", spaceUnits / 2), { t: "char", c: ".", u: 1 }, pageKey, key("hide", 1)];
}

var letters = {
    // 12.5 units per row.
    nb: [
        halves("qwertyuiopå", 5).concat([key("backspace", 1.5)]),
        [gap(0.25)].concat(halves("asdfghjkløæ", 5), [key("enter", 1.25)]),
        [key("shift", 1.75)].concat(halves("zxcvbnm!?", 5), [key("shift", 1.75)]),
        bottomRow(page("symbols", "?123", 1.25), 6),
    ],
    // 11.5 units per row.
    en: [
        halves("qwertyuiop", 5).concat([key("backspace", 1.5)]),
        [gap(0.5)].concat(halves("asdfghjkl", 5), [key("enter", 2)]),
        [key("shift", 1.25)].concat(halves("zxcvbnm!?", 5), [key("shift", 1.25)]),
        bottomRow(page("symbols", "?123", 1.25), 5),
    ],
};

var symbols = [
    halves("1234567890/", 5).concat([key("backspace", 1.5)]),
    [gap(0.25)].concat(halves("@#€%&-+()\"'", 5), [key("enter", 1.25)]),
    [page("symbols2", "=\\<", 1.75)].concat(halves("*:;!?_=<>", 4), [page("symbols2", "=\\<", 1.75)]),
    bottomRow(page("letters", "ABC", 1.25), 6),
];

var symbols2 = [
    halves("~`|•√π÷×¶∆\\", 5).concat([key("backspace", 1.5)]),
    [gap(0.25)].concat(halves("£$¥^°{}[]§©", 5), [key("enter", 1.25)]),
    [page("symbols", "?123", 1.75)].concat(halves("…®™✓¡¿«»½", 4), [page("symbols", "?123", 1.75)]),
    bottomRow(page("letters", "ABC", 1.25), 6),
];

var emoji = [
    halves("😀😂🤣😊😍😘😎🤔😅😭😢", 5).concat([key("backspace", 1.5)]),
    halves("😡😴🙄😬🤗🥳😇🤩😱🤯👀🙈", 6),
    halves("👍👎👏🙏💪👋🤝💖🔥✨🎉💯", 6),
    [page("letters", "ABC", 1.5), key("space", 4.75), split, key("space", 4.75), key("hide", 1.5)],
];

// Terminal mode: a tenkeyless keyboard, US layout. 18.5 units per row:
// the main block (15), a half-unit gap, the navigation block (3).
//   tchar  types c, or s with shift (shown small in the corner)
//   tkey   a named key (see app/src/keys.h); repeat keys repeat when held
//   mod    ctrl, alt or meta, sticky; shift and caps work as on letters
function tchars(s, shifted) {
    var keys = [];
    var a = Array.from(s), b = Array.from(shifted || "");
    for (var i = 0; i < a.length; ++i) keys.push({ t: "tchar", c: a[i], s: b[i] || "", u: 1 });
    return keys;
}
function tkey(name, u, label, repeat) {
    return { t: "tkey", name: name, label: label !== undefined ? label : name, u: u, repeat: !!repeat };
}
function mod(name, label, u) { return { t: "mod", name: name, label: label, u: u }; }
function fkeys(from, to) {
    var keys = [];
    for (var i = from; i <= to; ++i) keys.push(tkey("F" + i, 1));
    return keys;
}

var terminal = [
    [tkey("Esc", 1)].concat([gap(1)], fkeys(1, 4), [gap(0.5)], fkeys(5, 8), [gap(0.5)], fkeys(9, 12),
                            [gap(0.5), page("letters", "ABC", 1.5), key("hide", 1.5)]),
    tchars("`1234567890-=", "~!@#$%^&*()_+").concat([tkey("Backspace", 2, "", true), gap(0.5),
        tkey("Ins", 1), tkey("Home", 1), tkey("PgUp", 1, "PgUp", true)]),
    [tkey("Tab", 1.5)].concat(tchars("qwertyuiop[]", "QWERTYUIOP{}"), tchars("\\", "|"),
        [gap(0.5), tkey("Del", 1, "Del", true), tkey("End", 1), tkey("PgDn", 1, "PgDn", true)]),
    [{ t: "caps", u: 1.75 }].concat(tchars("asdfghjkl;'", "ASDFGHJKL:\""), [tkey("Enter", 2.25, "")]),
    [key("shift", 2.25)].concat(tchars("zxcvbnm,./", "ZXCVBNM<>?"),
        [key("shift", 2.75), gap(1.5), tkey("Up", 1, "", true)]),
    [mod("ctrl", "Ctrl", 1.25), mod("meta", "Meta", 1.25), mod("alt", "Alt", 1.25), tkey("Space", 7.5, ""),
     mod("alt", "Alt", 1.25), mod("meta", "Meta", 1.25), mod("ctrl", "Ctrl", 1.25), gap(0.5),
     tkey("Left", 1, "", true), tkey("Down", 1, "", true), tkey("Right", 1, "", true)],
];
// The last tchars("\\") above is one key: a backslash, | with shift.
terminal[2][13].u = 1.5;

function pageRows(pageName, layoutName) {
    if (pageName === "terminal") return terminal;
    if (pageName === "symbols") return symbols;
    if (pageName === "symbols2") return symbols2;
    if (pageName === "emoji") return emoji;
    return letters[layoutName] || letters.en;
}

// Without split: each row whole (space bar joined). With split: each row
// as { left: [...], right: [...] }.
function rows(pageName, layoutName, splitMode) {
    var result = [];
    var source = pageRows(pageName, layoutName);
    for (var r = 0; r < source.length; ++r) {
        var row = source[r];
        var at = -1;
        for (var i = 0; i < row.length; ++i) if (row[i].t === "split") at = i;
        if (splitMode && at >= 0) {
            result.push({ left: row.slice(0, at), right: row.slice(at + 1) });
            continue;
        }
        var whole = [];
        for (var j = 0; j < row.length; ++j) {
            var k = row[j];
            if (k.t === "split") continue;
            var last = whole[whole.length - 1];
            if (k.t === "space" && last && last.t === "space") {
                whole[whole.length - 1] = key("space", last.u + k.u);
            } else {
                whole.push(k);
            }
        }
        result.push(whole);
    }
    return result;
}

// Long-press alternatives; the top row offers its digit first, like AOSP.
var accents = {
    a: "àáâäãāą", e: "èéêëēęė", i: "ìíîïīį", o: "òóôöõōœ", u: "ùúûüū", y: "ýÿ",
    c: "çćč", n: "ñń", s: "ßśš", z: "žźż", l: "ł", d: "ð", t: "þ", g: "ğ",
    "ø": "öő", "æ": "ä", "å": "äáà",
    ".": ",?!:;…'\"-", ",": ";:'\"",
    "!": "¡", "?": "¿", "-": "–—_", "'": "’‘`", "\"": "“”„«»",
    "€": "$£¥¢", "%": "‰", "&": "§", "(": "[{<", ")": "]}>",
};

function alternatives(c, layoutName) {
    var list = Array.from(accents[c] || "");
    if (layoutName === "en" && (c === "a" || c === "o")) {
        list = list.concat(c === "a" ? ["å", "æ"] : ["ø"]);
    }
    if (topHints[c]) list.unshift(topHints[c]);
    return list;
}
