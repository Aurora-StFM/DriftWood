// SPDX-License-Identifier: GPL-3.0-or-later

#include "driftwood/engine.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <sys/stat.h>
#include <zlib.h>

#include "defines.h"
#include "dictionary/header/header_policy.h"
#include "dictionary/interface/dictionary_header_structure_policy.h"
#include "dictionary/property/historical_info.h"
#include "dictionary/property/ngram_context.h"
#include "dictionary/property/unigram_property.h"
#include "dictionary/structure/dictionary_structure_with_buffer_policy_factory.h"
#include "dictionary/utils/format_utils.h"
#include "suggest/core/dictionary/dictionary.h"
#include "suggest/core/layout/proximity_info.h"
#include "suggest/core/result/suggestion_results.h"
#include "suggest/core/session/dic_traverse_session.h"
#include "suggest/core/suggest_options.h"
#include "utils/autocorrection_threshold_utils.h"
#include "utils/char_utils.h"
#include "utils/int_array_view.h"

namespace driftwood {

using latinime::CodePointArrayView;

// ---------------------------------------------------------------- UTF-8

std::u32string toUtf32(const std::string &s)
{
    std::u32string out;
    for (size_t i = 0; i < s.size();) {
        const unsigned char c = s[i];
        char32_t cp;
        int len;
        if (c < 0x80) { cp = c; len = 1; }
        else if ((c >> 5) == 0x6) { cp = c & 0x1f; len = 2; }
        else if ((c >> 4) == 0xe) { cp = c & 0x0f; len = 3; }
        else if ((c >> 3) == 0x1e) { cp = c & 0x07; len = 4; }
        else { ++i; continue; } // invalid lead byte: skip
        if (i + len > s.size()) break;
        for (int k = 1; k < len; ++k) cp = (cp << 6) | (static_cast<unsigned char>(s[i + k]) & 0x3f);
        out.push_back(cp);
        i += len;
    }
    return out;
}

std::string toUtf8(const std::u32string &s)
{
    std::string out;
    for (char32_t cp : s) {
        if (cp < 0x80) out += static_cast<char>(cp);
        else if (cp < 0x800) { out += static_cast<char>(0xc0 | (cp >> 6)); out += static_cast<char>(0x80 | (cp & 0x3f)); }
        else if (cp < 0x10000) { out += static_cast<char>(0xe0 | (cp >> 12)); out += static_cast<char>(0x80 | ((cp >> 6) & 0x3f)); out += static_cast<char>(0x80 | (cp & 0x3f)); }
        else { out += static_cast<char>(0xf0 | (cp >> 18)); out += static_cast<char>(0x80 | ((cp >> 12) & 0x3f)); out += static_cast<char>(0x80 | ((cp >> 6) & 0x3f)); out += static_cast<char>(0x80 | (cp & 0x3f)); }
    }
    return out;
}

static std::vector<int> toCodePoints(const std::string &s)
{
    const std::u32string u = toUtf32(s);
    return std::vector<int>(u.begin(), u.end());
}

static std::string fromCodePoints(const int *cps, int count)
{
    std::u32string u;
    for (int i = 0; i < count && cps[i] != 0; ++i) u.push_back(static_cast<char32_t>(cps[i]));
    return toUtf8(u);
}

// ---------------------------------------------------------------- geometry

KeyboardGeometry KeyboardGeometry::fromRows(const std::vector<std::string> &rows, int keyWidth, int keyHeight)
{
    KeyboardGeometry g;
    size_t widest = 0;
    std::vector<std::u32string> urows;
    for (const auto &r : rows) {
        urows.push_back(toUtf32(r));
        widest = std::max(widest, urows.back().size());
    }
    g.width = static_cast<int>(widest) * keyWidth;
    g.height = static_cast<int>(urows.size()) * keyHeight;
    g.mostCommonKeyWidth = keyWidth;
    g.mostCommonKeyHeight = keyHeight;
    for (size_t r = 0; r < urows.size(); ++r) {
        const int offset = (g.width - static_cast<int>(urows[r].size()) * keyWidth) / 2;
        for (size_t c = 0; c < urows[r].size(); ++c) {
            g.keys.push_back({urows[r][c], offset + static_cast<int>(c) * keyWidth,
                              static_cast<int>(r) * keyHeight, keyWidth, keyHeight});
        }
    }
    return g;
}

const Key *KeyboardGeometry::find(char32_t codePoint) const
{
    for (const auto &k : keys) {
        if (k.codePoint == codePoint) return &k;
    }
    return nullptr;
}

// AOSP's defaults (config_keyboard_grid_width/height, ProximityInfo.java).
static constexpr int kGridWidth = 32;
static constexpr int kGridHeight = 16;
static constexpr float kSearchDistance = 1.2f;

static int squaredDistanceToEdge(const Key &k, int x, int y)
{
    const int left = k.x, right = k.x + k.width, top = k.y, bottom = k.y + k.height;
    const int ex = x < left ? left : (x > right ? right : x);
    const int ey = y < top ? top : (y > bottom ? bottom : y);
    const int dx = x - ex, dy = y - ey;
    return dx * dx + dy * dy;
}

// Port of ProximityInfo.java: for each grid cell, the keys whose edge is
// within 1.2 key widths of the cell's centre.
static std::unique_ptr<latinime::ProximityInfo> makeProximityInfo(const KeyboardGeometry &g)
{
    if (g.width <= 0 || g.height <= 0 || g.keys.empty() || g.mostCommonKeyWidth <= 0) return nullptr;
    std::vector<Key> keys = g.keys;
    std::stable_sort(keys.begin(), keys.end(), [](const Key &a, const Key &b) {
        return a.y != b.y ? a.y < b.y : a.x < b.x;
    });
    if (keys.size() > MAX_KEY_COUNT_IN_A_KEYBOARD) keys.resize(MAX_KEY_COUNT_IN_A_KEYBOARD);

    const int cellWidth = (g.width + kGridWidth - 1) / kGridWidth;
    const int cellHeight = (g.height + kGridHeight - 1) / kGridHeight;
    const int threshold = static_cast<int>(g.mostCommonKeyWidth * kSearchDistance);
    const int thresholdSquared = threshold * threshold;

    std::vector<int> proximity(kGridWidth * kGridHeight * MAX_PROXIMITY_CHARS_SIZE, NOT_A_CODE_POINT);
    for (int cy = 0; cy < kGridHeight; ++cy) {
        for (int cx = 0; cx < kGridWidth; ++cx) {
            const int centerX = cx * cellWidth + cellWidth / 2;
            const int centerY = cy * cellHeight + cellHeight / 2;
            int *cell = &proximity[(cy * kGridWidth + cx) * MAX_PROXIMITY_CHARS_SIZE];
            int n = 0;
            for (const auto &k : keys) {
                if (n >= MAX_PROXIMITY_CHARS_SIZE) break;
                if (squaredDistanceToEdge(k, centerX, centerY) < thresholdSquared) {
                    cell[n++] = static_cast<int>(k.codePoint);
                }
            }
        }
    }

    std::vector<int> xs, ys, ws, hs, codes;
    for (const auto &k : keys) {
        xs.push_back(k.x);
        ys.push_back(k.y);
        ws.push_back(k.width);
        hs.push_back(k.height);
        codes.push_back(static_cast<int>(k.codePoint));
    }
    return std::make_unique<latinime::ProximityInfo>(
        g.width, g.height, kGridWidth, kGridHeight, g.mostCommonKeyWidth,
        g.mostCommonKeyHeight > 0 ? g.mostCommonKeyHeight : g.mostCommonKeyWidth,
        proximity.data(), static_cast<int>(keys.size()), xs.data(), ys.data(), ws.data(),
        hs.data(), codes.data(), nullptr, nullptr, nullptr);
}

// ---------------------------------------------------------------- engine

struct Engine::Private {
    std::unique_ptr<latinime::Dictionary> dictionary;
    std::unique_ptr<latinime::DicTraverseSession> session;
    std::unique_ptr<latinime::ProximityInfo> proximity;
    KeyboardGeometry geometry;
    float threshold = Engine::kModestThreshold;
    bool blockOffensive = true;
};

Engine::Engine() : d(std::make_unique<Private>()) {}
Engine::~Engine() = default;

bool Engine::openDictionary(const std::string &path)
{
    struct stat st {};
    if (stat(path.c_str(), &st) != 0) return false;
    const int size = S_ISDIR(st.st_mode) ? 0 : static_cast<int>(st.st_size);
    auto policy = latinime::DictionaryStructureWithBufferPolicyFactory::newPolicyForExistingDictFile(
        path.c_str(), 0, size, false);
    if (!policy) return false;
    d->dictionary = std::make_unique<latinime::Dictionary>(nullptr, std::move(policy));
    // The session's large cache is for big main dictionaries.
    d->session = std::make_unique<latinime::DicTraverseSession>(nullptr, nullptr, true);
    return true;
}

bool Engine::hasDictionary() const { return d->dictionary != nullptr; }

void Engine::setKeyboard(const KeyboardGeometry &geometry)
{
    d->geometry = geometry;
    d->proximity = makeProximityInfo(geometry);
}

void Engine::setAutoCorrectionThreshold(float threshold) { d->threshold = threshold; }
void Engine::setBlockOffensiveWords(bool block) { d->blockOffensive = block; }

static latinime::NgramContext makeNgramContext(const std::vector<std::string> &previousWords,
                                               bool beginningOfSentence)
{
    int words[MAX_PREV_WORD_COUNT_FOR_N_GRAM][MAX_WORD_LENGTH] = {};
    int counts[MAX_PREV_WORD_COUNT_FOR_N_GRAM] = {};
    bool bos[MAX_PREV_WORD_COUNT_FOR_N_GRAM] = {};
    size_t n = 0;
    // Index 0 is the word right before the cursor.
    for (auto it = previousWords.rbegin(); it != previousWords.rend() && n < MAX_PREV_WORD_COUNT_FOR_N_GRAM; ++it, ++n) {
        const std::vector<int> cps = toCodePoints(*it);
        counts[n] = std::min<int>(static_cast<int>(cps.size()), MAX_WORD_LENGTH);
        std::copy(cps.begin(), cps.begin() + counts[n], words[n]);
    }
    if (beginningOfSentence) {
        // An empty previous word marked as the start of a sentence.
        if (n < MAX_PREV_WORD_COUNT_FOR_N_GRAM) {
            for (size_t i = n; i > 0; --i) {
                std::copy(words[i - 1], words[i - 1] + MAX_WORD_LENGTH, words[i]);
                counts[i] = counts[i - 1];
            }
            counts[0] = 0;
            bos[0] = true;
            ++n;
        }
    }
    if (n == 0) return latinime::NgramContext();
    return latinime::NgramContext(words, counts, bos, n);
}

static Suggestion toSuggestion(const latinime::SuggestedWord &w)
{
    Suggestion s;
    s.word = fromCodePoints(w.getCodePoint(), w.getCodePointCount());
    s.score = w.getScore();
    const int type = w.getType();
    s.exactMatch = type & latinime::Dictionary::KIND_FLAG_EXACT_MATCH;
    s.possiblyOffensive = type & latinime::Dictionary::KIND_FLAG_POSSIBLY_OFFENSIVE;
    s.appropriateForAutoCorrection =
        (type & latinime::Dictionary::KIND_FLAG_APPROPRIATE_FOR_AUTOCORRECTION)
        || (type & latinime::Dictionary::KIND_MASK_KIND) == latinime::Dictionary::KIND_WHITELIST;
    return s;
}

Result Engine::suggest(const std::vector<Tap> &typed, const std::vector<std::string> &previousWords,
                       bool beginningOfSentence)
{
    Result result;
    if (!d->dictionary || typed.empty()) return result;
    if (!d->proximity) setKeyboard(KeyboardGeometry::fromRows({"qwertyuiop", "asdfghjkl", "zxcvbnm"}));

    const int n = std::min<int>(static_cast<int>(typed.size()), MAX_WORD_LENGTH);
    std::vector<int> xs(n), ys(n), times(n), pointers(n, 0), codes(n);
    std::u32string typedWord;
    bool hasDigits = false;
    int upper = 0;
    for (int i = 0; i < n; ++i) {
        xs[i] = typed[i].x;
        ys[i] = typed[i].y;
        times[i] = i * 100;
        codes[i] = static_cast<int>(typed[i].codePoint);
        typedWord.push_back(typed[i].codePoint);
        if (typed[i].codePoint >= U'0' && typed[i].codePoint <= U'9') hasDigits = true;
        if (latinime::CharUtils::isAsciiUpper(codes[i])) ++upper;
    }

    // SuggestOptions: gesture, full edit distance, block offensive, space-aware
    // gesture, weight for locale (thousandths).
    int options[] = {0, 0, d->blockOffensive ? 1 : 0, 0, 1000};
    latinime::SuggestOptions suggestOptions(options, 5);
    latinime::SuggestionResults results(MAX_RESULTS);
    const latinime::NgramContext context = makeNgramContext(previousWords, beginningOfSentence);
    d->dictionary->getSuggestions(d->proximity.get(), d->session.get(), xs.data(), ys.data(),
                                  times.data(), pointers.data(), codes.data(), n, &context,
                                  &suggestOptions, NOT_A_WEIGHT_OF_LANG_MODEL_VS_SPATIAL_MODEL,
                                  &results);

    const std::string typedUtf8 = toUtf8(typedWord);
    bool typedFound = false;
    int firstTypedIndex = -1;
    for (const auto &w : results.takeSuggestions()) {
        Suggestion s = toSuggestion(w);
        if (s.word == typedUtf8) {
            // Like AOSP's removeDups(): the typed word isn't a suggestion.
            if (firstTypedIndex < 0) firstTypedIndex = static_cast<int>(result.suggestions.size());
            typedFound = true;
            continue;
        }
        if (std::none_of(result.suggestions.begin(), result.suggestions.end(),
                         [&](const Suggestion &o) { return o.word == s.word; })) {
            result.suggestions.push_back(std::move(s));
        }
    }
    result.typedWordValid = typedFound || isValidWord(typedUtf8);

    // Suggest.java: auto-correct only a word of 2+ characters that wasn't
    // itself suggested, without digits, not mostly capitals, when the first
    // suggestion allows it and its normalized score clears the threshold.
    if (!result.suggestions.empty() && n > 1 && !typedFound && !hasDigits && upper * 2 <= n) {
        const Suggestion &first = result.suggestions.front();
        if (first.appropriateForAutoCorrection) {
            const std::vector<int> after = toCodePoints(first.word);
            const float normalized = latinime::AutocorrectionThresholdUtils::calcNormalizedScore(
                codes.data(), n, after.data(), static_cast<int>(after.size()), first.score);
            result.autoCorrect = normalized >= d->threshold;
        }
    }
    return result;
}

std::vector<Suggestion> Engine::predict(const std::vector<std::string> &previousWords, bool beginningOfSentence)
{
    std::vector<Suggestion> out;
    if (!d->dictionary) return out;
    latinime::SuggestionResults results(MAX_RESULTS);
    const latinime::NgramContext context = makeNgramContext(previousWords, beginningOfSentence);
    d->dictionary->getPredictions(&context, &results);
    for (const auto &w : results.takeSuggestions()) out.push_back(toSuggestion(w));
    return out;
}

bool Engine::isValidWord(const std::string &word) const
{
    return probability(word) != NOT_A_PROBABILITY;
}

int Engine::probability(const std::string &word) const
{
    if (!d->dictionary) return NOT_A_PROBABILITY;
    const std::vector<int> cps = toCodePoints(word);
    if (cps.empty()) return NOT_A_PROBABILITY;
    return d->dictionary->getProbability(CodePointArrayView(cps.data(), cps.size()));
}

std::vector<Tap> Engine::tapsForWord(const KeyboardGeometry &geometry, const std::string &word)
{
    std::vector<Tap> taps;
    for (char32_t c : toUtf32(word)) {
        Tap t;
        t.codePoint = c;
        const Key *k = geometry.find(c);
        if (!k) k = geometry.find(static_cast<char32_t>(latinime::CharUtils::toLowerCase(static_cast<int>(c))));
        if (k) {
            t.x = k->x + k->width / 2;
            t.y = k->y + k->height / 2;
        }
        taps.push_back(t);
    }
    return taps;
}

// ---------------------------------------------------------------- building

// "key=value,key=value"; values can't contain commas in AOSP's lists, except
// the header's description, which comes before date= and version=.
static std::map<std::string, std::string> parseFields(const std::string &line)
{
    std::map<std::string, std::string> fields;
    size_t pos = line.find_first_not_of(' ');
    while (pos != std::string::npos && pos < line.size()) {
        const size_t eq = line.find('=', pos);
        if (eq == std::string::npos) break;
        size_t end = line.find(',', eq);
        // A comma followed by something that isn't "key=" belongs to the value.
        while (end != std::string::npos) {
            const size_t nextEq = line.find('=', end);
            const size_t nextComma = line.find(',', end + 1);
            if (nextEq != std::string::npos && (nextComma == std::string::npos || nextEq < nextComma)) break;
            end = nextComma;
        }
        fields[line.substr(pos, eq - pos)] = line.substr(eq + 1, end == std::string::npos ? std::string::npos : end - eq - 1);
        pos = end == std::string::npos ? end : end + 1;
    }
    return fields;
}

bool buildDictionary(const std::string &wordListPath, const std::string &outputPath, std::string *error, int *wordCount)
{
    auto fail = [&](const std::string &msg) {
        if (error) *error = msg;
        return false;
    };
    gzFile in = gzopen(wordListPath.c_str(), "rb");
    if (!in) return fail("can't open " + wordListPath);

    std::vector<std::string> lines;
    char buf[4096];
    while (gzgets(in, buf, sizeof buf)) {
        std::string l(buf);
        while (!l.empty() && (l.back() == '\n' || l.back() == '\r')) l.pop_back();
        lines.push_back(std::move(l));
    }
    gzclose(in);
    if (lines.empty() || lines[0].rfind("dictionary=", 0) != 0) return fail("not an AOSP word list: " + wordListPath);

    const auto header = parseFields(lines[0]);
    latinime::DictionaryHeaderStructurePolicy::AttributeMap attributes;
    for (const auto &[k, v] : header) {
        if (k == "locale") continue;
        attributes[toCodePoints(k)] = toCodePoints(v);
    }
    const auto localeIt = header.find("locale");
    const std::vector<int> locale = toCodePoints(localeIt != header.end() ? localeIt->second : "");

    auto policy = latinime::DictionaryStructureWithBufferPolicyFactory::newPolicyForOnMemoryDict(
        latinime::FormatUtils::VERSION_403, locale, &attributes);
    if (!policy) return fail("can't create an in-memory dictionary");

    int words = 0;
    struct Pending {
        std::vector<int> word;
        int probability = 0;
        bool notAWord = false;
        bool offensive = false;
        std::vector<latinime::UnigramProperty::ShortcutProperty> shortcuts;
    };
    std::unique_ptr<Pending> pending;
    auto flushPending = [&]() -> bool {
        if (!pending) return true;
        const latinime::UnigramProperty prop(false, pending->notAWord, false, pending->offensive,
                                             pending->probability, latinime::HistoricalInfo(),
                                             std::move(pending->shortcuts));
        const CodePointArrayView word(pending->word.data(), pending->word.size());
        // A dynamic dictionary grows in an "extended region" with a 1 MiB
        // limit; LatinIME's own user dictionaries garbage-collect by writing
        // the dictionary out and reopening it. Do the same.
        if (policy->needsToRunGC(true /* mindsBlockByGC */)) {
            if (!policy->flushWithGC(outputPath.c_str())) return false;
            policy = latinime::DictionaryStructureWithBufferPolicyFactory::newPolicyForExistingDictFile(
                outputPath.c_str(), 0, 0, true /* isUpdatable */);
            if (!policy) return false;
        }
        if (policy->addUnigramEntry(word, &prop)) ++words;
        pending.reset();
        return true;
    };

    for (size_t i = 1; i < lines.size(); ++i) {
        const std::string &l = lines[i];
        if (l.rfind(" word=", 0) == 0) {
            if (!flushPending()) return fail("can't write " + outputPath + " while compacting");
            const auto f = parseFields(l);
            pending = std::make_unique<Pending>();
            pending->word = toCodePoints(f.at("word"));
            if (pending->word.empty() || pending->word.size() > MAX_WORD_LENGTH) { pending.reset(); continue; }
            const auto fIt = f.find("f");
            pending->probability = fIt != f.end() ? std::atoi(fIt->second.c_str()) : 0;
            pending->notAWord = f.count("not_a_word") && f.at("not_a_word") == "true";
            pending->offensive = f.count("possibly_offensive") && f.at("possibly_offensive") == "true";
        } else if (l.rfind("  shortcut=", 0) == 0 && pending) {
            const auto f = parseFields(l);
            const std::string fv = f.count("f") ? f.at("f") : "0";
            // dicttool writes "whitelist" as probability 15.
            const int p = fv == "whitelist" ? 15 : std::atoi(fv.c_str());
            pending->shortcuts.emplace_back(toCodePoints(f.at("shortcut")), p);
        }
    }
    if (!flushPending()) return fail("can't write " + outputPath + " while compacting");
    if (words == 0) return fail("no words in " + wordListPath);

    if (!policy->flushWithGC(outputPath.c_str())) return fail("can't write " + outputPath);
    if (wordCount) *wordCount = words;
    return true;
}

} // namespace driftwood
