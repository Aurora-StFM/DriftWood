// SPDX-License-Identifier: GPL-3.0-or-later
//
// driftwood-mkdict WORDLIST(.combined[.gz]) OUTPUT.dict
// Builds a dictionary folder from an AOSP word list.

#include "driftwood/engine.h"

#include <cstdio>

int main(int argc, char **argv)
{
    if (argc != 3) {
        std::fprintf(stderr, "usage: %s WORDLIST.combined[.gz] OUTPUT.dict\n", argv[0]);
        return 2;
    }
    std::string error;
    int words = 0;
    if (!driftwood::buildDictionary(argv[1], argv[2], &error, &words)) {
        std::fprintf(stderr, "driftwood-mkdict: %s\n", error.c_str());
        return 1;
    }
    std::printf("%s: %d words\n", argv[2], words);
    return 0;
}
