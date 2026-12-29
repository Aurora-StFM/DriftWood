// SPDX-License-Identifier: GPL-3.0-or-later
//
// The keyboard's brain: turns key presses into text the way AOSP's LatinIME
// does. The word being typed is shown underlined (the "preedit") while the
// suggestion strip offers corrections; space or punctuation ends the word and
// may replace it with the autocorrection, and backspace right after that
// puts back what was typed.

#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QStringList>
#include <QVariantList>

#include <map>
#include <memory>
#include <vector>

#include <driftwood/engine.h>

class QSettings;
class TextSink;

class KeyboardController : public QObject
{
    Q_OBJECT
    // Three slots, left to right; the middle one is the main candidate.
    Q_PROPERTY(QStringList suggestions READ suggestions NOTIFY suggestionsChanged)
    // The middle suggestion replaces the typed word when the word ends.
    Q_PROPERTY(bool autoCorrectPending READ autoCorrectPending NOTIFY suggestionsChanged)
    Q_PROPERTY(bool composing READ composing NOTIFY suggestionsChanged)
    // 0 off, 1 next letter only, 2 caps lock.
    Q_PROPERTY(int shiftState READ shiftState NOTIFY shiftStateChanged)
    // letters, symbols, symbols2, emoji
    Q_PROPERTY(QString page READ page WRITE setPage NOTIFY pageChanged)
    Q_PROPERTY(QString language READ language NOTIFY languageChanged)
    Q_PROPERTY(QString languageName READ languageName NOTIFY languageChanged)
    // Which key layout the language uses: nb or en.
    Q_PROPERTY(QString layout READ layout NOTIFY languageChanged)
    Q_PROPERTY(bool active READ active NOTIFY activeChanged)
    // This text field gets suggestions (not passwords, numbers, terminals).
    Q_PROPERTY(bool suggestionsEnabled READ suggestionsEnabled NOTIFY fieldChanged)

    // Settings, saved in ~/.config/driftwood/keyboard.conf.
    Q_PROPERTY(bool autoCorrect READ autoCorrect WRITE setAutoCorrect NOTIFY settingsChanged)
    Q_PROPERTY(bool autoCapitalize READ autoCapitalize WRITE setAutoCapitalize NOTIFY settingsChanged)
    Q_PROPERTY(bool showSuggestions READ showSuggestions WRITE setShowSuggestions NOTIFY settingsChanged)
    Q_PROPERTY(bool doubleSpacePeriod READ doubleSpacePeriod WRITE setDoubleSpacePeriod NOTIFY settingsChanged)
    // Split in two halves when the keyboard is wide (landscape).
    Q_PROPERTY(bool splitKeyboard READ splitKeyboard WRITE setSplitKeyboard NOTIFY settingsChanged)
    Q_PROPERTY(QStringList languages READ languages WRITE setLanguages NOTIFY settingsChanged)
    Q_PROPERTY(QVariantList availableLanguages READ availableLanguages CONSTANT)

public:
    KeyboardController(TextSink *sink, QSettings *settings, const QStringList &dictionaryDirs,
                       QObject *parent = nullptr);
    ~KeyboardController() override;

    QStringList suggestions() const { return m_slots; }
    bool autoCorrectPending() const { return m_autoCorrectPending; }
    bool composing() const { return !m_word.empty(); }
    int shiftState() const { return m_shift; }
    QString page() const { return m_page; }
    void setPage(const QString &page);
    QString language() const { return m_language; }
    QString languageName() const;
    QString layout() const;
    bool active() const;
    bool suggestionsEnabled() const;

    bool autoCorrect() const { return m_autoCorrect; }
    void setAutoCorrect(bool on);
    bool autoCapitalize() const { return m_autoCapitalize; }
    void setAutoCapitalize(bool on);
    bool showSuggestions() const { return m_showSuggestions; }
    void setShowSuggestions(bool on);
    bool doubleSpacePeriod() const { return m_doubleSpacePeriod; }
    void setDoubleSpacePeriod(bool on);
    bool splitKeyboard() const { return m_splitKeyboard; }
    void setSplitKeyboard(bool on);
    QStringList languages() const { return m_languages; }
    void setLanguages(const QStringList &languages);
    QVariantList availableLanguages() const;

    // The letter keys as laid out on screen: a list of {c, x, y, w, h}, in
    // the same coordinates as the taps.
    Q_INVOKABLE void setKeys(const QVariantList &keys, int width, int height);
    // A key that types text. x and y say where the finger was (for the
    // spelling correction), or -1 when unknown (symbols, long-press accents).
    Q_INVOKABLE void typeChar(const QString &text, qreal x = -1, qreal y = -1);
    Q_INVOKABLE void backspace();
    Q_INVOKABLE void space();
    Q_INVOKABLE void enter();
    Q_INVOKABLE void pickSuggestion(int slot);
    Q_INVOKABLE void pressShift();
    Q_INVOKABLE void nextLanguage();
    Q_INVOKABLE void setLanguage(const QString &code);
    Q_INVOKABLE void hide();

    // For the tests: whether a dictionary was found for the language.
    bool hasDictionary(const QString &code);

Q_SIGNALS:
    void suggestionsChanged();
    void shiftStateChanged();
    void pageChanged();
    void languageChanged();
    void activeChanged();
    void fieldChanged();
    void settingsChanged();
    void hideRequested();

private:
    struct Typed {
        QString text;
        driftwood::Tap tap;
    };
    struct Correction {
        QString original;
        QString corrected;
        QString separator;
        bool valid() const { return !corrected.isEmpty(); }
    };

    driftwood::Engine *engine();
    QString word() const;
    bool composingInApp() const; // the word is in the app, not a preedit
    bool autoCorrectAllowed() const;
    bool capitalizationAllowed() const;
    bool atSentenceStart() const;
    void previousWords(std::vector<std::string> *words, bool *sentenceStart) const;

    void commitText(const QString &text);
    void deleteText(const QString &text);
    void endWord(bool allowCorrection, const QString &separator);
    void clearWord();
    void afterEdit();
    void updateSuggestions();
    void updateAutoShift();
    void setShift(int state, bool automatic);
    void onActiveChanged();
    void onSurroundingText();
    void onFieldChanged();
    void save();

    TextSink *m_sink;
    QSettings *m_settings;
    QStringList m_dictionaryDirs;
    std::map<QString, std::unique_ptr<driftwood::Engine>> m_engines;
    driftwood::KeyboardGeometry m_geometry;

    std::vector<Typed> m_word;
    QString m_before; // text before the cursor (and before the preedit)
    QStringList m_slots{QString(), QString(), QString()};
    QString m_best;
    bool m_autoCorrectPending = false;
    Correction m_lastCorrection;
    bool m_autoSpace = false; // we added a space after a picked suggestion
    QElapsedTimer m_lastSpace;
    bool m_spaceAfterWord = false;
    bool m_typedInField = false;

    int m_shift = 0;
    bool m_shiftAuto = false;
    QElapsedTimer m_lastShiftPress;
    QString m_page = QStringLiteral("letters");
    QString m_language;

    bool m_autoCorrect = true;
    bool m_autoCapitalize = true;
    bool m_showSuggestions = true;
    bool m_doubleSpacePeriod = true;
    bool m_splitKeyboard = true;
    QStringList m_languages;
};
