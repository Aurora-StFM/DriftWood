// SPDX-License-Identifier: GPL-3.0-or-later
#include "controller.h"

#include "keys.h"
#include "textsink.h"

#include <QDir>
#include <QFileInfo>
#include <QLocale>
#include <QRegularExpression>
#include <QSettings>
#include <QTextBoundaryFinder>

#include <algorithm>

namespace {

struct LanguageInfo {
    const char *code;
    const char *name;
    const char *layout;
    const char *shortName; // on the space bar when typing in several
};

// Every language with a word list in dictionaries/source.
const LanguageInfo kLanguages[] = {
    {"nb", "Norsk", "nb", "Norsk"},
    {"en_US", "English (US)", "en", "English"},
    {"en_GB", "English (UK)", "en", "English (UK)"},
};

const LanguageInfo *findLanguage(const QString &code)
{
    for (const auto &l : kLanguages) {
        if (code == QLatin1String(l.code)) {
            return &l;
        }
    }
    return nullptr;
}

QStringList defaultLanguages()
{
    const QString locale = QLocale::system().name();
    if (locale.startsWith(QLatin1String("nb")) || locale.startsWith(QLatin1String("nn"))
        || locale.startsWith(QLatin1String("no"))) {
        return {QStringLiteral("nb"), QStringLiteral("en_US")};
    }
    if (locale == QLatin1String("en_GB")) {
        return {QStringLiteral("en_GB")};
    }
    return {QStringLiteral("en_US")};
}

// Suggestions in the language of the last words count this much more, so a
// sentence stays in its language when both offer something.
constexpr double kLanguageBias = 1.15;

// Characters that end a word and may trigger the autocorrection (AOSP's
// word separators, roughly). Others, like @ / # _, end it as typed.
bool correctsBefore(const QString &ch)
{
    static const QString separators = QStringLiteral(" .,;:!?)]}\"»\n");
    return ch.size() == 1 && separators.contains(ch);
}

// Punctuation that swaps places with a space the keyboard added itself:
// "word |" + "." becomes "word. |", like AOSP's phantom space.
bool swapsWithAutoSpace(const QString &ch)
{
    static const QString punctuation = QStringLiteral(".,;:!?");
    return ch.size() == 1 && punctuation.contains(ch);
}

QString chopGrapheme(const QString &text)
{
    if (text.isEmpty()) {
        return text;
    }
    QTextBoundaryFinder finder(QTextBoundaryFinder::Grapheme, text);
    finder.toEnd();
    const int previous = finder.toPreviousBoundary();
    return text.left(previous < 0 ? 0 : previous);
}

char32_t firstCodePoint(const QString &text)
{
    const auto ucs4 = text.toUcs4();
    return ucs4.isEmpty() ? 0 : char32_t(ucs4.first());
}

} // namespace

KeyboardController::KeyboardController(TextSink *sink, QSettings *settings, const QStringList &dictionaryDirs,
                                       QObject *parent)
    : QObject(parent)
    , m_sink(sink)
    , m_settings(settings)
    , m_dictionaryDirs(dictionaryDirs)
{
    m_autoCorrect = m_settings->value(QStringLiteral("autoCorrect"), true).toBool();
    m_autoCapitalize = m_settings->value(QStringLiteral("autoCapitalize"), true).toBool();
    m_showSuggestions = m_settings->value(QStringLiteral("showSuggestions"), true).toBool();
    m_doubleSpacePeriod = m_settings->value(QStringLiteral("doubleSpacePeriod"), true).toBool();
    m_splitKeyboard = m_settings->value(QStringLiteral("splitKeyboard"), true).toBool();
    m_autoTerminal = m_settings->value(QStringLiteral("autoTerminal"), true).toBool();
    m_multilingual = m_settings->value(QStringLiteral("multilingual"), true).toBool();
    for (const QString &code : m_settings->value(QStringLiteral("languages")).toStringList()) {
        if (findLanguage(code) && !m_languages.contains(code)) {
            m_languages << code;
        }
    }
    if (m_languages.isEmpty()) {
        m_languages = defaultLanguages();
    }
    m_language = m_settings->value(QStringLiteral("language")).toString();
    if (!m_languages.contains(m_language)) {
        m_language = m_languages.first();
    }
    m_wordLanguage = m_language;

    // The app's answers arrive while we are still handling a key, so look
    // at them once that is done.
    connect(m_sink, &TextSink::activeChanged, this, &KeyboardController::onActiveChanged, Qt::QueuedConnection);
    connect(m_sink, &TextSink::surroundingTextChanged, this, &KeyboardController::onSurroundingText, Qt::QueuedConnection);
    connect(m_sink, &TextSink::contentTypeChanged, this, &KeyboardController::onFieldChanged, Qt::QueuedConnection);
    connect(m_sink, &TextSink::resetRequested, this, [this] {
        // The app finished the word itself (the user tapped elsewhere).
        clearWord();
        m_lastCorrection = {};
        m_autoSpace = false;
        m_before = m_sink->textBeforeCursor();
        afterEdit();
    }, Qt::QueuedConnection);

    m_before = m_sink->textBeforeCursor();
    updateAutoShift();
}

KeyboardController::~KeyboardController() = default;

// ---------------------------------------------------------------- state

QString KeyboardController::languageName() const
{
    if (multilingualActive()) {
        QStringList names;
        for (const QString &code : activeLanguages()) {
            names << QString::fromUtf8(findLanguage(code)->shortName);
        }
        names.removeDuplicates();
        return names.join(QStringLiteral(" · "));
    }
    const auto *l = findLanguage(m_language);
    return l ? QString::fromUtf8(l->name) : m_language;
}

QStringList KeyboardController::activeLanguages() const
{
    if (!multilingualActive()) {
        return {m_language};
    }
    QStringList list{m_language};
    for (const QString &code : m_languages) {
        if (code != m_language) {
            list << code;
        }
    }
    return list;
}

void KeyboardController::noteWordLanguage(const QString &word)
{
    // A word found in exactly one language says which one we're writing.
    if (!multilingualActive() || word.isEmpty()) {
        return;
    }
    QStringList found;
    const std::string utf8 = word.toStdString();
    const std::string lower = word.toLower().toStdString();
    for (const QString &code : activeLanguages()) {
        driftwood::Engine *e = engineFor(code);
        if (e && (e->isValidWord(utf8) || e->isValidWord(lower))) {
            found << code;
        }
    }
    if (found.size() == 1) {
        m_wordLanguage = found.first();
    }
}

QString KeyboardController::layout() const
{
    const auto *l = findLanguage(m_language);
    return l ? QString::fromLatin1(l->layout) : QStringLiteral("en");
}

bool KeyboardController::active() const
{
    return m_sink->active();
}

QVariantList KeyboardController::availableLanguages() const
{
    QVariantList list;
    for (const auto &l : kLanguages) {
        list << QVariantMap{{QStringLiteral("code"), QString::fromLatin1(l.code)},
                            {QStringLiteral("name"), QString::fromUtf8(l.name)}};
    }
    return list;
}

bool KeyboardController::suggestionsEnabled() const
{
    if (!m_showSuggestions) {
        return false;
    }
    switch (m_sink->purpose()) {
    case TextSink::PurposeDigits:
    case TextSink::PurposeNumber:
    case TextSink::PurposePhone:
    case TextSink::PurposeUrl:
    case TextSink::PurposeEmail:
    case TextSink::PurposePassword:
    case TextSink::PurposeDate:
    case TextSink::PurposeTime:
    case TextSink::PurposeDatetime:
    case TextSink::PurposeTerminal:
        return false;
    default:
        break;
    }
    return !(m_sink->hint() & (TextSink::HintHiddenText | TextSink::HintSensitiveData));
}

bool KeyboardController::autoCorrectAllowed() const
{
    if (!m_autoCorrect || !suggestionsEnabled()) {
        return false;
    }
    // An app that asks for completion but not correction means it.
    const uint hint = m_sink->hint();
    return !((hint & TextSink::HintAutoCompletion) && !(hint & TextSink::HintAutoCorrection));
}

bool KeyboardController::capitalizationAllowed() const
{
    if (!m_autoCapitalize) {
        return false;
    }
    switch (m_sink->purpose()) {
    case TextSink::PurposeNormal:
    case TextSink::PurposeAlpha:
    case TextSink::PurposeName:
        break;
    default:
        return false;
    }
    const uint hint = m_sink->hint();
    if (hint & (TextSink::HintLowercase | TextSink::HintHiddenText | TextSink::HintSensitiveData)) {
        return false;
    }
    const uint smart = TextSink::HintAutoCompletion | TextSink::HintAutoCorrection | TextSink::HintAutoCapitalization;
    // Apps that set the smart hints but leave out capitalization don't want it.
    return !(hint & smart) || (hint & TextSink::HintAutoCapitalization);
}

bool KeyboardController::atSentenceStart() const
{
    int spaces = 0;
    int i = int(m_before.size());
    while (i > 0 && m_before.at(i - 1) == QLatin1Char(' ')) {
        --i;
        ++spaces;
    }
    if (i == 0) {
        return true;
    }
    const QChar last = m_before.at(i - 1);
    if (last == QLatin1Char('\n')) {
        return true;
    }
    return spaces > 0 && (last == QLatin1Char('.') || last == QLatin1Char('!') || last == QLatin1Char('?'));
}

void KeyboardController::previousWords(std::vector<std::string> *words, bool *sentenceStart) const
{
    static const QRegularExpression whitespace(QStringLiteral("\\s+"));
    static const QRegularExpression edges(QStringLiteral("^[^\\w'-]+|[^\\w'-]+$"),
                                          QRegularExpression::UseUnicodePropertiesOption);
    const QStringList tokens = m_before.split(whitespace, Qt::SkipEmptyParts);
    QStringList found;
    *sentenceStart = true;
    for (int i = int(tokens.size()) - 1; i >= 0 && found.size() < 3; --i) {
        const QString &token = tokens.at(i);
        if (token.endsWith(QLatin1Char('.')) || token.endsWith(QLatin1Char('!')) || token.endsWith(QLatin1Char('?'))) {
            break; // the previous sentence
        }
        QString w = token;
        w.remove(edges);
        if (w.isEmpty()) {
            break;
        }
        found.prepend(w);
        *sentenceStart = false;
    }
    for (const QString &w : found) {
        words->push_back(w.toStdString());
    }
}

driftwood::Engine *KeyboardController::engineFor(const QString &code)
{
    auto it = m_engines.find(code);
    if (it != m_engines.end()) {
        return it->second.get();
    }
    std::unique_ptr<driftwood::Engine> e;
    const QString name = QStringLiteral("main_%1.dict").arg(code);
    for (const QString &dir : m_dictionaryDirs) {
        const QString path = QDir(dir).filePath(name);
        if (QFileInfo(path).isDir()) {
            auto candidate = std::make_unique<driftwood::Engine>();
            if (candidate->openDictionary(QFile::encodeName(path).toStdString())) {
                candidate->setBlockOffensiveWords(true);
                if (!m_geometry.keys.empty()) {
                    candidate->setKeyboard(m_geometry);
                }
                e = std::move(candidate);
                break;
            }
        }
    }
    if (!e) {
        qWarning("DriftWood: no dictionary %s in %s", qPrintable(name), qPrintable(m_dictionaryDirs.join(QLatin1Char(':'))));
    }
    auto *raw = e.get();
    m_engines[code] = std::move(e); // remember misses too
    return raw;
}

bool KeyboardController::hasDictionary(const QString &code)
{
    return engineFor(code);
}

QString KeyboardController::word() const
{
    QString w;
    for (const auto &t : m_word) {
        w += t.text;
    }
    return w;
}

bool KeyboardController::composingInApp() const
{
    return !m_sink->supportsComposing();
}

// ---------------------------------------------------------------- settings

void KeyboardController::save()
{
    m_settings->setValue(QStringLiteral("autoCorrect"), m_autoCorrect);
    m_settings->setValue(QStringLiteral("autoCapitalize"), m_autoCapitalize);
    m_settings->setValue(QStringLiteral("showSuggestions"), m_showSuggestions);
    m_settings->setValue(QStringLiteral("doubleSpacePeriod"), m_doubleSpacePeriod);
    m_settings->setValue(QStringLiteral("splitKeyboard"), m_splitKeyboard);
    m_settings->setValue(QStringLiteral("autoTerminal"), m_autoTerminal);
    m_settings->setValue(QStringLiteral("multilingual"), m_multilingual);
    m_settings->setValue(QStringLiteral("languages"), m_languages);
    m_settings->setValue(QStringLiteral("language"), m_language);
    m_settings->sync();
    Q_EMIT settingsChanged();
}

void KeyboardController::setAutoCorrect(bool on)
{
    if (m_autoCorrect != on) {
        m_autoCorrect = on;
        save();
        updateSuggestions();
    }
}

void KeyboardController::setAutoCapitalize(bool on)
{
    if (m_autoCapitalize != on) {
        m_autoCapitalize = on;
        save();
        updateAutoShift();
    }
}

void KeyboardController::setShowSuggestions(bool on)
{
    if (m_showSuggestions != on) {
        m_showSuggestions = on;
        save();
        Q_EMIT fieldChanged();
        updateSuggestions();
    }
}

void KeyboardController::setDoubleSpacePeriod(bool on)
{
    if (m_doubleSpacePeriod != on) {
        m_doubleSpacePeriod = on;
        save();
    }
}

void KeyboardController::setMultilingual(bool on)
{
    if (m_multilingual != on) {
        m_multilingual = on;
        save();
        Q_EMIT languageChanged(); // the space bar label
        updateSuggestions();
    }
}

void KeyboardController::setAutoTerminal(bool on)
{
    if (m_autoTerminal != on) {
        m_autoTerminal = on;
        save();
    }
}

void KeyboardController::setSplitKeyboard(bool on)
{
    if (m_splitKeyboard != on) {
        m_splitKeyboard = on;
        save();
    }
}

void KeyboardController::setLanguages(const QStringList &languages)
{
    QStringList valid;
    for (const QString &code : languages) {
        if (findLanguage(code) && !valid.contains(code)) {
            valid << code;
        }
    }
    if (valid.isEmpty() || valid == m_languages) {
        return;
    }
    m_languages = valid;
    if (!m_languages.contains(m_language)) {
        setLanguage(m_languages.first());
    }
    save();
    Q_EMIT languageChanged();
    updateSuggestions();
}

void KeyboardController::setLanguage(const QString &code)
{
    if (!findLanguage(code) || code == m_language) {
        return;
    }
    endWord(false, QString());
    m_language = code;
    m_wordLanguage = code;
    save();
    Q_EMIT languageChanged();
    afterEdit();
}

void KeyboardController::nextLanguage()
{
    const int i = int(m_languages.indexOf(m_language));
    setLanguage(m_languages.at((i + 1) % m_languages.size()));
}

void KeyboardController::setPage(const QString &page)
{
    if (m_page == page) {
        return;
    }
    if (page == QLatin1String("terminal")) {
        endWord(false, QString());
        if (m_shift == 1) {
            setShift(0, false);
        }
    } else if (m_page == QLatin1String("terminal")) {
        m_ctrl = m_alt = m_meta = 0;
        Q_EMIT modifiersChanged();
    }
    m_page = page;
    Q_EMIT pageChanged();
    if (page != QLatin1String("terminal")) {
        afterEdit();
    } else {
        updateSuggestions();
    }
}

// ---------------------------------------------------------------- terminal mode

void KeyboardController::toggleTerminal()
{
    const bool on = m_page != QLatin1String("terminal");
    m_terminalPinned = on;
    setPage(on ? QStringLiteral("terminal") : QStringLiteral("letters"));
}

void KeyboardController::pressModifier(const QString &name)
{
    int *state = name == QLatin1String("ctrl") ? &m_ctrl
        : name == QLatin1String("alt")         ? &m_alt
        : name == QLatin1String("meta")        ? &m_meta
                                               : nullptr;
    if (!state) {
        return;
    }
    const bool quick = m_lastModifier == name && m_lastModifierPress.isValid() && m_lastModifierPress.elapsed() < 400;
    m_lastModifier = name;
    m_lastModifierPress.start();
    if (*state == 2) {
        *state = 0;
    } else if (*state == 1) {
        *state = quick ? 2 : 0; // double tap locks
    } else {
        *state = 1;
    }
    Q_EMIT modifiersChanged();
}

void KeyboardController::releaseOneShotModifiers()
{
    bool changed = false;
    for (int *state : {&m_ctrl, &m_alt, &m_meta}) {
        if (*state == 1) {
            *state = 0;
            changed = true;
        }
    }
    if (changed) {
        Q_EMIT modifiersChanged();
    }
    if (m_shift == 1) {
        setShift(0, false);
    }
}

void KeyboardController::sendCombo(int key, unsigned keysym, const QString &keyLabel)
{
    QList<int> modifiers;
    QStringList names;
    if (m_ctrl) {
        modifiers << KEY_LEFTCTRL;
        names << QStringLiteral("Ctrl");
    }
    if (m_alt) {
        modifiers << KEY_LEFTALT;
        names << QStringLiteral("Alt");
    }
    if (m_meta) {
        modifiers << KEY_LEFTMETA;
        names << QStringLiteral("Meta");
    }
    if (m_shift) {
        modifiers << KEY_LEFTSHIFT;
        names << QStringLiteral("Shift");
    }
    names << keyLabel;
    m_sink->sendKeyCombo(modifiers, key, keysym, names.join(QLatin1Char('+')));
    releaseOneShotModifiers();
}

void KeyboardController::terminalChar(const QString &base, const QString &shifted)
{
    if (base.isEmpty()) {
        return;
    }
    if (!anyModifier()) {
        // Plain typing goes in as text, so it is right whatever keyboard
        // layout Plasma uses.
        QString text = base;
        if (m_shift > 0) {
            text = !shifted.isEmpty() ? shifted : base.toUpper();
        }
        commitText(text);
        if (m_shift == 1) {
            setShift(0, false);
        }
        return;
    }
    const int code = driftwood::keys::codeForChar(base.at(0));
    if (!code) {
        commitText(base);
        releaseOneShotModifiers();
        return;
    }
    sendCombo(code, base.at(0).toLower().unicode(), base.toUpper());
}

void KeyboardController::terminalKey(const QString &name)
{
    const auto *k = driftwood::keys::named(name);
    if (!k) {
        return;
    }
    if (!anyModifier() && !m_shift) {
        if (name == QLatin1String("Space")) {
            commitText(QStringLiteral(" "));
            return;
        }
        if (name == QLatin1String("Backspace")) {
            m_sink->sendKey(Qt::Key_Backspace);
            m_before = chopGrapheme(m_before);
            return;
        }
        if (name == QLatin1String("Enter")) {
            m_sink->sendKey(Qt::Key_Return);
            m_before += QLatin1Char('\n');
            return;
        }
    }
    sendCombo(k->code, k->keysym, name);
}

// ---------------------------------------------------------------- keys

void KeyboardController::setKeys(const QVariantList &keys, int width, int height)
{
    driftwood::KeyboardGeometry g;
    g.width = width;
    g.height = height;
    std::map<int, int> widths, heights;
    for (const QVariant &v : keys) {
        const QVariantMap m = v.toMap();
        driftwood::Key k;
        k.codePoint = firstCodePoint(m.value(QStringLiteral("c")).toString().toLower());
        k.x = qRound(m.value(QStringLiteral("x")).toReal());
        k.y = qRound(m.value(QStringLiteral("y")).toReal());
        k.width = qRound(m.value(QStringLiteral("w")).toReal());
        k.height = qRound(m.value(QStringLiteral("h")).toReal());
        if (!k.codePoint || k.width <= 0 || k.height <= 0) {
            continue;
        }
        ++widths[k.width];
        ++heights[k.height];
        g.keys.push_back(k);
    }
    if (g.keys.empty()) {
        return;
    }
    auto mostCommon = [](const std::map<int, int> &counts) {
        return std::max_element(counts.begin(), counts.end(),
                                [](const auto &a, const auto &b) { return a.second < b.second; })->first;
    };
    g.mostCommonKeyWidth = mostCommon(widths);
    g.mostCommonKeyHeight = mostCommon(heights);
    m_geometry = g;
    for (auto &entry : m_engines) {
        if (entry.second) {
            entry.second->setKeyboard(m_geometry);
        }
    }
}

void KeyboardController::typeChar(const QString &base, qreal x, qreal y)
{
    if (base.isEmpty()) {
        return;
    }
    m_typedInField = true;
    m_lastSpace.invalidate();

    QString text = base;
    if (m_shift > 0) {
        const QString upper = base.toUpper();
        if (upper.size() == base.size()) { // keep ß rather than "SS"
            text = upper;
        }
    }
    const bool letter = text.at(0).isLetter() || text.at(0).isMark();
    const bool wordChar = letter
        || (composing() && (text == QLatin1String("'") || text == QStringLiteral("’") || text == QLatin1String("-")));
    if (letter && m_shift == 1) {
        setShift(0, false);
    }

    if (wordChar && suggestionsEnabled() && engine()) {
        m_autoSpace = false;
        m_lastCorrection = {};
        Typed t;
        t.text = text;
        t.tap.codePoint = firstCodePoint(base.toLower());
        t.tap.x = x < 0 ? -1 : qRound(x);
        t.tap.y = y < 0 ? -1 : qRound(y);
        m_word.push_back(t);
        if (composingInApp()) {
            commitText(text);
        } else {
            m_sink->setPreedit(word());
        }
        updateSuggestions();
        return;
    }

    if (composing()) {
        endWord(correctsBefore(text), text);
        m_autoSpace = false;
    } else if (m_autoSpace && swapsWithAutoSpace(text) && m_before.endsWith(QLatin1Char(' '))) {
        deleteText(QStringLiteral(" "));
        commitText(text + QLatin1Char(' '));
        m_lastCorrection = {};
    } else {
        commitText(text);
        m_autoSpace = false;
        m_lastCorrection = {};
    }
    afterEdit();
}

void KeyboardController::space()
{
    m_typedInField = true;
    if (composing()) {
        endWord(true, QStringLiteral(" "));
        m_autoSpace = false;
        m_spaceAfterWord = true;
        m_lastSpace.start();
    } else if (m_autoSpace) {
        // The space is already there.
        m_autoSpace = false;
        m_spaceAfterWord = true;
        m_lastSpace.start();
    } else if (m_doubleSpacePeriod && m_spaceAfterWord && m_lastSpace.isValid() && m_lastSpace.elapsed() < 1200
               && m_before.size() >= 2 && m_before.endsWith(QLatin1Char(' '))
               && m_before.at(m_before.size() - 2).isLetterOrNumber()) {
        // Two quick spaces after a word: ". "
        deleteText(QStringLiteral(" "));
        commitText(QStringLiteral(". "));
        m_lastSpace.invalidate();
        m_lastCorrection = {};
    } else {
        m_spaceAfterWord = !m_before.isEmpty() && m_before.back().isLetterOrNumber();
        commitText(QStringLiteral(" "));
        m_lastSpace.start();
        m_lastCorrection = {};
    }
    afterEdit();
}

void KeyboardController::backspace()
{
    m_lastSpace.invalidate();
    if (composing()) {
        m_word.pop_back();
        if (composingInApp()) {
            m_sink->sendKey(Qt::Key_Backspace);
            m_before = chopGrapheme(m_before);
            m_lastEdit.start();
        } else {
            m_sink->setPreedit(word());
        }
        if (!composing()) {
            afterEdit();
        } else {
            updateSuggestions();
        }
        return;
    }
    const Correction c = m_lastCorrection;
    m_lastCorrection = {};
    if (c.valid() && m_before.endsWith(c.corrected + c.separator)) {
        // Undo the autocorrection, like AOSP.
        deleteText(c.corrected + c.separator);
        commitText(c.original + c.separator);
        afterEdit();
        return;
    }
    m_autoSpace = false;
    m_sink->sendKey(Qt::Key_Backspace);
    m_before = chopGrapheme(m_before);
    m_lastEdit.start();
    afterEdit();
}

void KeyboardController::enter()
{
    m_typedInField = true;
    m_lastSpace.invalidate();
    if (composing()) {
        endWord(true, QString());
    } else if (m_autoSpace && m_before.endsWith(QLatin1Char(' '))) {
        deleteText(QStringLiteral(" "));
    }
    m_autoSpace = false;
    m_lastCorrection = {};
    m_sink->sendKey(Qt::Key_Return);
    m_before += QLatin1Char('\n');
    m_lastEdit.start();
    afterEdit();
}

void KeyboardController::pickSuggestion(int slot)
{
    if (slot < 0 || slot >= m_slots.size() || m_slots.at(slot).isEmpty()) {
        return;
    }
    m_typedInField = true;
    m_lastSpace.invalidate();
    const QString chosen = m_slots.at(slot);
    noteWordLanguage(chosen);
    if (composing()) {
        const QString typed = word();
        if (composingInApp()) {
            if (chosen != typed) {
                deleteText(typed);
                commitText(chosen + QLatin1Char(' '));
            } else {
                commitText(QStringLiteral(" "));
            }
        } else {
            commitText(chosen + QLatin1Char(' '));
        }
        clearWord();
    } else {
        commitText(chosen + QLatin1Char(' '));
    }
    m_autoSpace = true;
    m_lastCorrection = {};
    afterEdit();
}

void KeyboardController::pressShift()
{
    const bool quick = m_lastShiftPress.isValid() && m_lastShiftPress.elapsed() < 400;
    m_lastShiftPress.start();
    if (m_shift == 2) {
        setShift(0, false);
    } else if (m_shift == 1 && quick && !m_shiftAuto) {
        setShift(2, false); // double tap: caps lock
    } else if (m_shift == 1) {
        setShift(0, false);
    } else {
        setShift(1, false);
    }
}

void KeyboardController::toggleCapsLock()
{
    setShift(m_shift == 2 ? 0 : 2, false);
}

void KeyboardController::hide()
{
    endWord(false, QString());
    afterEdit();
    Q_EMIT hideRequested();
}

// ---------------------------------------------------------------- editing

void KeyboardController::commitText(const QString &text)
{
    m_sink->commit(text);
    m_before += text;
    m_lastEdit.start();
}

void KeyboardController::deleteText(const QString &text)
{
    m_sink->deleteBefore(text);
    m_lastEdit.start();
    if (m_before.endsWith(text)) {
        m_before.chop(text.size());
    }
}

void KeyboardController::endWord(bool allowCorrection, const QString &separator)
{
    if (!composing()) {
        if (!separator.isEmpty()) {
            commitText(separator);
        }
        return;
    }
    const QString typed = word();
    const QString out = (allowCorrection && m_autoCorrectPending && !m_best.isEmpty()) ? m_best : typed;
    if (composingInApp()) {
        if (out != typed) {
            deleteText(typed);
            commitText(out + separator);
        } else if (!separator.isEmpty()) {
            commitText(separator);
        }
    } else {
        commitText(out + separator);
    }
    m_lastCorrection = out != typed ? Correction{typed, out, separator} : Correction{};
    noteWordLanguage(out);
    clearWord();
}

void KeyboardController::clearWord()
{
    m_word.clear();
    m_best.clear();
    m_autoCorrectPending = false;
}

void KeyboardController::afterEdit()
{
    updateAutoShift();
    updateSuggestions();
}

void KeyboardController::updateSuggestions()
{
    QStringList slotTexts{QString(), QString(), QString()};
    bool pending = false;
    QString best;

    // One engine per language in use; with several, their suggestions are
    // merged by score, favouring the language of the last words.
    std::vector<std::pair<QString, driftwood::Engine *>> engines;
    if (suggestionsEnabled() && m_page != QLatin1String("terminal")) {
        for (const QString &code : activeLanguages()) {
            if (driftwood::Engine *e = engineFor(code)) {
                engines.emplace_back(code, e);
            }
        }
    }
    if (!engines.empty()) {
        std::vector<std::string> previous;
        bool sentenceStart = false;
        previousWords(&previous, &sentenceStart);
        const QString leaning = multilingualActive() ? m_wordLanguage : m_language;
        auto weigh = [&](const QString &code, int score) {
            return code == leaning && engines.size() > 1 ? score * (score >= 0 ? kLanguageBias : 1 / kLanguageBias) : double(score);
        };
        struct Candidate {
            QString word;
            double score;
        };

        if (composing()) {
            std::vector<driftwood::Tap> taps;
            for (const auto &t : m_word) {
                taps.push_back(t.tap);
            }
            const QString typed = word();
            const bool allCaps = typed.size() > 1 && typed == typed.toUpper() && typed != typed.toLower();
            const bool firstCap = typed.at(0).isUpper();
            auto cased = [&](const std::string &utf8) {
                QString w = QString::fromStdString(utf8);
                if (allCaps) {
                    w = w.toUpper();
                } else if (firstCap && !w.isEmpty()) {
                    w[0] = w.at(0).toUpper();
                }
                return w;
            };

            std::vector<Candidate> merged;
            QStringList validIn;
            QString correction, correctionLanguage;
            double correctionScore = 0;
            for (const auto &[code, e] : engines) {
                const driftwood::Result result = e->suggest(taps, previous, sentenceStart);
                if (result.typedWordValid) {
                    validIn << code;
                }
                for (const auto &s : result.suggestions) {
                    merged.push_back({cased(s.word), weigh(code, s.score)});
                }
                if (result.autoCorrect && !result.suggestions.empty()) {
                    const double score = weigh(code, result.suggestions.front().score);
                    if (correction.isEmpty() || score > correctionScore) {
                        correction = cased(result.suggestions.front().word);
                        correctionLanguage = code;
                        correctionScore = score;
                    }
                }
            }
            std::stable_sort(merged.begin(), merged.end(),
                             [](const Candidate &a, const Candidate &b) { return a.score > b.score; });
            QStringList candidates;
            for (const auto &c : merged) {
                if (c.word != typed && !candidates.contains(c.word)) {
                    candidates << c.word;
                }
            }
            // A word that is right in another of the languages stays as typed.
            bool validElsewhere = false;
            for (const QString &code : validIn) {
                validElsewhere |= code != correctionLanguage;
            }
            pending = autoCorrectAllowed() && !correction.isEmpty() && !allCaps && !validElsewhere
                && correction != typed;
            if (pending) {
                best = correction;
                candidates.removeAll(correction);
                slotTexts = {typed, correction, candidates.value(0)};
            } else {
                slotTexts = {candidates.value(0), typed, candidates.value(1)};
            }
        } else {
            std::vector<Candidate> merged;
            for (const auto &[code, e] : engines) {
                for (const auto &s : e->predict(previous, sentenceStart)) {
                    merged.push_back({QString::fromStdString(s.word), weigh(code, s.score)});
                }
            }
            std::stable_sort(merged.begin(), merged.end(),
                             [](const Candidate &a, const Candidate &b) { return a.score > b.score; });
            QStringList words;
            for (const auto &c : merged) {
                if (words.size() == 3) {
                    break;
                }
                if (!words.contains(c.word)) {
                    words << c.word;
                }
            }
            slotTexts = {words.value(1), words.value(0), words.value(2)};
        }
    }

    if (slotTexts != m_slots || pending != m_autoCorrectPending || best != m_best) {
        m_slots = slotTexts;
        m_autoCorrectPending = pending;
        m_best = best;
    }
    Q_EMIT suggestionsChanged();
}

void KeyboardController::setShift(int state, bool automatic)
{
    m_shiftAuto = automatic && state == 1;
    if (m_shift != state) {
        m_shift = state;
        Q_EMIT shiftStateChanged();
    }
}

void KeyboardController::updateAutoShift()
{
    if (composing() || m_shift == 2 || m_page == QLatin1String("terminal")) {
        return;
    }
    const bool cap = capitalizationAllowed() && atSentenceStart();
    if (cap && m_shift == 0) {
        setShift(1, true);
    } else if (!cap && m_shift == 1 && m_shiftAuto) {
        setShift(0, false);
    }
}

// ---------------------------------------------------------------- the app

void KeyboardController::onActiveChanged()
{
    clearWord();
    m_lastCorrection = {};
    m_autoSpace = false;
    m_lastSpace.invalidate();
    m_typedInField = false;
    m_before = m_sink->textBeforeCursor();
    if (m_shift != 2) {
        setShift(0, false);
    }
    onFieldChanged();
    Q_EMIT activeChanged();
}

void KeyboardController::onFieldChanged()
{
    if (!m_typedInField) {
        switch (m_sink->purpose()) {
        case TextSink::PurposeDigits:
        case TextSink::PurposeNumber:
        case TextSink::PurposePhone:
        case TextSink::PurposeDate:
        case TextSink::PurposeTime:
        case TextSink::PurposeDatetime:
            if (!m_terminalPinned) {
                setPage(QStringLiteral("symbols"));
            }
            break;
        case TextSink::PurposeTerminal:
            setPage(m_autoTerminal || m_terminalPinned ? QStringLiteral("terminal") : QStringLiteral("letters"));
            break;
        default:
            setPage(m_terminalPinned ? QStringLiteral("terminal") : QStringLiteral("letters"));
            break;
        }
    }
    Q_EMIT fieldChanged();
    afterEdit();
}

void KeyboardController::onSurroundingText()
{
    if (!m_sink->supportsComposing()) {
        return; // only fake keys: our own record is all there is
    }
    const QString reported = m_sink->textBeforeCursor();
    // Apps answer after a round trip through KWin, often still describing
    // the text before the keyboard's latest change. Such a report is an
    // older version of what we know (one is the start of the other); taking
    // it would make capitals and the double-space period a word late. Keep
    // ours then; anything else (the cursor moved, the app changed the text)
    // is news.
    const bool stale = reported != m_before && m_lastEdit.isValid() && m_lastEdit.elapsed() < 1000
        && (m_before.startsWith(reported) || reported.startsWith(m_before));
    if (qEnvironmentVariableIsSet("DRIFTWOOD_DEBUG")) {
        qDebug("DriftWood: app reports %s%s", qPrintable(reported.right(40)), stale ? " (older than ours, ignored)" : "");
    }
    if (stale) {
        return;
    }
    m_before = reported;
    if (!composing()) {
        afterEdit();
    }
}
