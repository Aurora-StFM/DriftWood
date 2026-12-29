// SPDX-License-Identifier: GPL-3.0-or-later
//
// Key layouts, AOSP's tablet arrangement. Each row is a list of keys; u is
// the width in key units (a letter is 1). Key types:
//   char   types c (with a digit hint for the top row)
//   gap    empty space
//   backspace, enter, shift, space, emoji, hide, lang
//   page   switches to the page in "to", labelled "label"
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

function bottomRow(pageKey, spaceUnits) {
    return [pageKey, key("emoji", 1), { t: "char", c: ",", u: 1 }, key("space", spaceUnits),
            { t: "char", c: ".", u: 1 }, pageKey, key("hide", 1)];
}

var letters = {
    // 12.5 units per row.
    nb: [
        chars("qwertyuiopå").concat([key("backspace", 1.5)]),
        [gap(0.25)].concat(chars("asdfghjkløæ"), [key("enter", 1.25)]),
        [key("shift", 1.75)].concat(chars("zxcvbnm!?"), [key("shift", 1.75)]),
        bottomRow(page("symbols", "?123", 1.25), 6),
    ],
    // 11.5 units per row.
    en: [
        chars("qwertyuiop").concat([key("backspace", 1.5)]),
        [gap(0.5)].concat(chars("asdfghjkl"), [key("enter", 2)]),
        [key("shift", 1.25)].concat(chars("zxcvbnm!?"), [key("shift", 1.25)]),
        bottomRow(page("symbols", "?123", 1.25), 5),
    ],
};

var symbols = [
    chars("1234567890/").concat([key("backspace", 1.5)]),
    [gap(0.25)].concat(chars("@#€%&-+()\"'"), [key("enter", 1.25)]),
    [page("symbols2", "=\\<", 1.75)].concat(chars("*:;!?_=<>"), [page("symbols2", "=\\<", 1.75)]),
    bottomRow(page("letters", "ABC", 1.25), 6),
];

var symbols2 = [
    chars("~`|•√π÷×¶∆\\").concat([key("backspace", 1.5)]),
    [gap(0.25)].concat(chars("£$¥^°{}[]§©"), [key("enter", 1.25)]),
    [page("symbols", "?123", 1.75)].concat(chars("…®™✓¡¿«»½"), [page("symbols", "?123", 1.75)]),
    bottomRow(page("letters", "ABC", 1.25), 6),
];

var emoji = [
    chars("😀😂🤣😊😍😘😎🤔😅😭😢").concat([key("backspace", 1.5)]),
    chars("😡😴🙄😬🤗🥳😇🤩😱🤯👀🙈"),
    chars("👍👎👏🙏💪👋🤝💖🔥✨🎉💯"),
    [page("letters", "ABC", 1.5), key("space", 9.5), key("hide", 1.5)],
];

function rows(pageName, layoutName) {
    if (pageName === "symbols") return symbols;
    if (pageName === "symbols2") return symbols2;
    if (pageName === "emoji") return emoji;
    return letters[layoutName] || letters.en;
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
