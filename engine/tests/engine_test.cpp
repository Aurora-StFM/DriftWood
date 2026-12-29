// SPDX-License-Identifier: GPL-3.0-or-later
//
// engine_test SOURCE_DIR WORK_DIR: builds the Norwegian and US English
// dictionaries from the word lists and checks a few typical typos.

#include "driftwood/engine.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>

static int failures = 0;

static void check(bool ok, const std::string &what)
{
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
    if (!ok) ++failures;
}

static driftwood::Engine *load(const std::string &src, const std::string &work, const std::string &lang)
{
    const std::string out = work + "/test_" + lang + ".dict";
    std::filesystem::remove_all(out);
    std::string error;
    int words = 0;
    const bool built = driftwood::buildDictionary(src + "/" + lang + "_wordlist.combined.gz", out, &error, &words);
    check(built && words > 100000, "build " + lang + " (" + std::to_string(words) + " words) " + error);
    auto *engine = new driftwood::Engine;
    check(engine->openDictionary(out), "open " + lang);
    return engine;
}

// Types `typed` on the layout and checks the first suggestion and whether
// it would auto-correct.
static void expect(driftwood::Engine &e, const driftwood::KeyboardGeometry &g, const std::string &typed,
                   const std::string &first, bool autoCorrect)
{
    const auto r = e.suggest(driftwood::Engine::tapsForWord(g, typed));
    const std::string got = r.suggestions.empty() ? "(none)" : r.suggestions[0].word;
    check(got == first && r.autoCorrect == autoCorrect,
          typed + " -> " + got + (r.autoCorrect ? " (auto)" : "") + ", want " + first + (autoCorrect ? " (auto)" : ""));
}

int main(int argc, char **argv)
{
    if (argc != 3) return 2;
    const std::string src = argv[1], work = argv[2];

    const auto nbKeys = driftwood::KeyboardGeometry::fromRows({"qwertyuiopå", "asdfghjkløæ", "zxcvbnm"});
    driftwood::Engine *nb = load(src, work, "nb");
    nb->setKeyboard(nbKeys);
    expect(*nb, nbKeys, "fprdi", "fordi", true);
    expect(*nb, nbKeys, "bokstsv", "bokstav", true);
    expect(*nb, nbKeys, "kjore", "kjøre", true);
    expect(*nb, nbKeys, "datamskin", "datamaskin", true);
    check(nb->isValidWord("takk") && !nb->isValidWord("tkak"), "nb: takk is a word, tkak isn't");
    const auto valid = nb->suggest(driftwood::Engine::tapsForWord(nbKeys, "hjem"));
    check(valid.typedWordValid && !valid.autoCorrect, "nb: a correct word isn't auto-corrected");

    const auto enKeys = driftwood::KeyboardGeometry::fromRows({"qwertyuiop", "asdfghjkl", "zxcvbnm"});
    driftwood::Engine *en = load(src, work, "en_US");
    en->setKeyboard(enKeys);
    expect(*en, enKeys, "teh", "the", true);
    expect(*en, enKeys, "keyboatd", "keyboard", true);
    expect(*en, enKeys, "recieve", "receive", true);
    expect(*en, enKeys, "im", "I'm", true); // whitelist shortcut

    delete nb;
    delete en;
    std::printf("%d failure(s)\n", failures);
    return failures ? 1 : 0;
}
