// SPDX-License-Identifier: GPL-3.0-or-later
//
// DriftWood's typing engine: AOSP LatinIME's suggestion and autocorrect
// engine behind a small C++ API without JNI.
//
// Coordinates are in whatever unit the keyboard uses (pixels), as long as
// the keyboard geometry and the taps use the same one.

#pragma once

#include <memory>
#include <string>
#include <vector>

namespace driftwood {

// One key the engine should know about (letters, and anything else that
// types a character). Special keys (shift, backspace, enter) stay out.
struct Key {
    char32_t codePoint = 0;
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
};

struct KeyboardGeometry {
    int width = 0;
    int height = 0;
    int mostCommonKeyWidth = 0;
    int mostCommonKeyHeight = 0;
    std::vector<Key> keys;

    // A keyboard made of rows of equally wide keys, each row centred like on
    // a phone keyboard. Rows are UTF-8, one character per key. Handy for
    // tests and the command-line tool.
    static KeyboardGeometry fromRows(const std::vector<std::string> &rows,
                                     int keyWidth = 100, int keyHeight = 150);

    const Key *find(char32_t codePoint) const;
};

// One touch: the character the key under the finger produced, and where
// the finger was. Use -1 for x and y when the position isn't known.
struct Tap {
    char32_t codePoint = 0;
    int x = -1;
    int y = -1;
};

struct Suggestion {
    std::string word; // UTF-8
    int score = 0;
    bool exactMatch = false;
    bool possiblyOffensive = false;
    bool appropriateForAutoCorrection = false;
};

struct Result {
    // Best first. The typed word itself is not included.
    std::vector<Suggestion> suggestions;
    // The typed word is in the dictionary.
    bool typedWordValid = false;
    // Replace the typed word with suggestions[0] when the user ends the word
    // (space, punctuation), following AOSP's rules.
    bool autoCorrect = false;
};

class Engine {
public:
    // AOSP's "modest" auto-correction threshold (the default setting).
    static constexpr float kModestThreshold = 0.185f;
    static constexpr float kAggressiveThreshold = 0.067f;

    Engine();
    ~Engine();
    Engine(const Engine &) = delete;
    Engine &operator=(const Engine &) = delete;

    // A LatinIME dictionary: a version 2 .dict file or a version 4 .dict
    // folder (what buildDictionary() writes).
    bool openDictionary(const std::string &path);
    bool hasDictionary() const;

    void setKeyboard(const KeyboardGeometry &geometry);
    void setAutoCorrectionThreshold(float threshold);
    void setBlockOffensiveWords(bool block);

    // Suggestions for the word being typed. previousWords are the words
    // before it, oldest first (up to three are used); beginningOfSentence
    // says the word starts a sentence.
    Result suggest(const std::vector<Tap> &typed,
                   const std::vector<std::string> &previousWords = {},
                   bool beginningOfSentence = false);

    // Next-word predictions after previousWords (needs n-gram data in the
    // dictionary).
    std::vector<Suggestion> predict(const std::vector<std::string> &previousWords,
                                    bool beginningOfSentence = false);

    bool isValidWord(const std::string &word) const;
    int probability(const std::string &word) const;

    // Taps at the centres of the keys that spell word (case-folded for the
    // lookup), for tests. Characters without a key get no position.
    static std::vector<Tap> tapsForWord(const KeyboardGeometry &geometry, const std::string &word);

private:
    struct Private;
    std::unique_ptr<Private> d;
};

// Builds a version 4 dictionary folder from an AOSP word list
// (*.combined or *.combined.gz). Returns false and sets error on failure.
bool buildDictionary(const std::string &wordListPath, const std::string &outputPath,
                     std::string *error = nullptr, int *wordCount = nullptr);

// UTF-8 helpers.
std::u32string toUtf32(const std::string &utf8);
std::string toUtf8(const std::u32string &utf32);

} // namespace driftwood
