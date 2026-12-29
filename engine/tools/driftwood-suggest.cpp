// SPDX-License-Identifier: GPL-3.0-or-later
//
// driftwood-suggest [--layout ROWS] [--prev WORD]... DICT WORD...
//
// Types each WORD on a simulated keyboard (taps at key centres) and prints
// the engine's suggestions, with "->" marking an auto-correction.
// ROWS is a comma-separated list of key rows, e.g. the default
// "qwertyuiop,asdfghjkl,zxcvbnm"; --layout nb uses the Norwegian rows.

#include "driftwood/engine.h"

#include <cstdio>
#include <cstring>
#include <sstream>

static std::vector<std::string> splitRows(const std::string &s)
{
    if (s == "nb" || s == "no") return {"qwertyuiopå", "asdfghjkløæ", "zxcvbnm"};
    if (s == "en") return {"qwertyuiop", "asdfghjkl", "zxcvbnm"};
    std::vector<std::string> rows;
    std::stringstream ss(s);
    std::string row;
    while (std::getline(ss, row, ',')) rows.push_back(row);
    return rows;
}

int main(int argc, char **argv)
{
    std::string layout = "en";
    std::vector<std::string> prev;
    std::vector<std::string> args;
    bool sentenceStart = false;
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--layout") && i + 1 < argc) layout = argv[++i];
        else if (!std::strcmp(argv[i], "--prev") && i + 1 < argc) prev.push_back(argv[++i]);
        else if (!std::strcmp(argv[i], "--sentence-start")) sentenceStart = true;
        else args.push_back(argv[i]);
    }
    if (args.size() < 2) {
        std::fprintf(stderr, "usage: %s [--layout nb|en|ROWS] [--prev WORD]... [--sentence-start] DICT WORD...\n", argv[0]);
        return 2;
    }
    driftwood::Engine engine;
    if (!engine.openDictionary(args[0])) {
        std::fprintf(stderr, "driftwood-suggest: can't open dictionary %s\n", args[0].c_str());
        return 1;
    }
    const auto geometry = driftwood::KeyboardGeometry::fromRows(splitRows(layout));
    engine.setKeyboard(geometry);
    for (size_t i = 1; i < args.size(); ++i) {
        const auto result = engine.suggest(driftwood::Engine::tapsForWord(geometry, args[i]), prev, sentenceStart);
        std::printf("%s%s:", args[i].c_str(), result.typedWordValid ? " (valid)" : "");
        for (size_t k = 0; k < result.suggestions.size() && k < 5; ++k) {
            const auto &s = result.suggestions[k];
            std::printf(" %s%s(%d)", k == 0 && result.autoCorrect ? "-> " : "", s.word.c_str(), s.score);
        }
        std::printf("\n");
    }
    return 0;
}
