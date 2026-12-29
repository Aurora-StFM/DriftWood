// SPDX-License-Identifier: GPL-3.0-or-later
//
// The keyboard's typing behaviour, against the in-memory text field:
// composing, autocorrect and its undo, suggestion picks, auto-capitals,
// fields without suggestions, and apps reached only through fake keys.

#include "controller.h"
#include "localsink.h"

#include <QSettings>
#include <QTemporaryDir>
#include <QTest>

class ControllerTest : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_dir;
    std::unique_ptr<QSettings> m_settings;
    std::unique_ptr<LocalSink> m_sink;
    std::unique_ptr<KeyboardController> m_kb;
    QHash<QString, QPointF> m_centres;

    // The Norwegian letter rows, 100x150 keys, like the QML lays them out.
    void layOut()
    {
        const QStringList rows{QStringLiteral("qwertyuiopå"), QStringLiteral("asdfghjkløæ"), QStringLiteral("zxcvbnm")};
        const double offsets[] = {0, 25, 175};
        QVariantList keys;
        m_centres.clear();
        for (int r = 0; r < rows.size(); ++r) {
            const auto letters = rows[r].toUcs4();
            for (int i = 0; i < letters.size(); ++i) {
                const QString c = QString::fromUcs4(reinterpret_cast<const char32_t *>(&letters[i]), 1);
                const double x = offsets[r] + i * 108, y = r * 159;
                keys << QVariantMap{{"c", c}, {"x", x}, {"y", y}, {"w", 100}, {"h", 150}};
                m_centres[c] = QPointF(x + 50, y + 75);
            }
        }
        m_kb->setKeys(keys, 1300, 640);
    }

    void tap(const QString &word)
    {
        for (const uint cp : word.toUcs4()) {
            const QString c = QString::fromUcs4(reinterpret_cast<const char32_t *>(&cp), 1);
            const QString lower = c.toLower();
            if (c == QLatin1String(" ")) {
                m_kb->space();
            } else if (m_centres.contains(lower)) {
                m_kb->typeChar(lower, m_centres[lower].x(), m_centres[lower].y());
            } else {
                m_kb->typeChar(c);
            }
            QCoreApplication::processEvents();
        }
    }

    QString text() const { return m_sink->text(); }

private Q_SLOTS:
    void init()
    {
        m_settings = std::make_unique<QSettings>(m_dir.filePath(QStringLiteral("keyboard.conf")), QSettings::IniFormat);
        m_settings->clear();
        m_settings->setValue(QStringLiteral("languages"), QStringList{QStringLiteral("nb"), QStringLiteral("en_US")});
        m_sink = std::make_unique<LocalSink>();
        m_kb = std::make_unique<KeyboardController>(m_sink.get(), m_settings.get(),
                                                    QStringList{QStringLiteral(DRIFTWOOD_BUILD_DICTIONARIES)});
        QVERIFY(m_kb->hasDictionary(QStringLiteral("nb")));
        layOut();
        QCoreApplication::processEvents();
    }

    void startsCapitalized()
    {
        QCOMPARE(m_kb->shiftState(), 1);
        tap(QStringLiteral("hei"));
        QCOMPARE(m_sink->preedit(), QStringLiteral("Hei"));
        QCOMPARE(m_kb->shiftState(), 0);
    }

    void composesAndCorrects()
    {
        tap(QStringLiteral("jeg kommer ikke "));
        QCOMPARE(text(), QStringLiteral("Jeg kommer ikke "));
        tap(QStringLiteral("fprdi"));
        QCOMPARE(m_sink->preedit(), QStringLiteral("fprdi"));
        QVERIFY(m_kb->autoCorrectPending());
        QCOMPARE(m_kb->suggestions().at(1), QStringLiteral("fordi"));
        tap(QStringLiteral(" "));
        QCOMPARE(text(), QStringLiteral("Jeg kommer ikke fordi "));
        QVERIFY(m_sink->preedit().isEmpty());
    }

    void backspaceUndoesCorrection()
    {
        tap(QStringLiteral("jeg vet fprdi "));
        QCOMPARE(text(), QStringLiteral("Jeg vet fordi "));
        m_kb->backspace();
        QCoreApplication::processEvents();
        QCOMPARE(text(), QStringLiteral("Jeg vet fprdi "));
        m_kb->backspace(); // a plain backspace now
        QCoreApplication::processEvents();
        QCOMPARE(text(), QStringLiteral("Jeg vet fprdi"));
    }

    void punctuationCorrectsToo()
    {
        tap(QStringLiteral("bokstsv."));
        QCOMPARE(text(), QStringLiteral("Bokstav."));
    }

    void validWordStays()
    {
        tap(QStringLiteral("takk "));
        QCOMPARE(text(), QStringLiteral("Takk "));
    }

    void pickAndPunctuate()
    {
        tap(QStringLiteral("datamskin"));
        const int slot = m_kb->suggestions().indexOf(QStringLiteral("Datamaskin"));
        QVERIFY(slot >= 0);
        m_kb->pickSuggestion(slot);
        QCoreApplication::processEvents();
        QCOMPARE(text(), QStringLiteral("Datamaskin "));
        tap(QStringLiteral("."));
        QCOMPARE(text(), QStringLiteral("Datamaskin. "));
        QCOMPARE(m_kb->shiftState(), 1); // new sentence
    }

    void capitalsDontLagBehindSlowApps()
    {
        m_sink->setReportLag(true);
        tap(QStringLiteral("takk. hei. ja "));
        QCOMPARE(text(), QStringLiteral("Takk. Hei. Ja "));
    }

    void doubleSpacePeriod()
    {
        tap(QStringLiteral("takk  "));
        QCOMPARE(text(), QStringLiteral("Takk. "));
        QCOMPARE(m_kb->shiftState(), 1);
    }

    void shiftLock()
    {
        m_kb->pressShift(); // auto shift off
        m_kb->pressShift(); // on
        m_kb->pressShift(); // quick second tap: lock
        QCOMPARE(m_kb->shiftState(), 2);
        tap(QStringLiteral("nav"));
        QCOMPARE(m_sink->preedit(), QStringLiteral("NAV"));
        QVERIFY(!m_kb->autoCorrectPending());
    }

    void passwordFieldsGetNoSuggestions()
    {
        m_sink->setContentType(TextSink::HintHiddenText | TextSink::HintSensitiveData, TextSink::PurposePassword);
        QCoreApplication::processEvents();
        tap(QStringLiteral("fprdi "));
        QCOMPARE(text(), QStringLiteral("fprdi "));
        QVERIFY(m_kb->suggestions().join(QString()).isEmpty());
    }

    void numberFieldsOpenSymbols()
    {
        m_sink->setContentType(0, TextSink::PurposeNumber);
        QCoreApplication::processEvents();
        QCOMPARE(m_kb->page(), QStringLiteral("symbols"));
    }

    void fakeKeyAppsStillGetCorrections()
    {
        // KWin's Latin hint: the app only gets key presses, no preedit.
        m_sink->setContentType(TextSink::HintLatin, TextSink::PurposeNormal);
        QCoreApplication::processEvents();
        tap(QStringLiteral("fprdi"));
        QCOMPARE(text(), QStringLiteral("Fprdi"));
        tap(QStringLiteral(" "));
        QCOMPARE(text(), QStringLiteral("Fordi "));
    }

    void terminalTypesTextAndCombos()
    {
        m_kb->toggleTerminal();
        QCOMPARE(m_kb->page(), QStringLiteral("terminal"));
        QCOMPARE(m_kb->shiftState(), 0); // no auto capitals in terminals
        m_kb->terminalChar(QStringLiteral("l"), QStringLiteral("L"));
        m_kb->terminalChar(QStringLiteral("s"), QStringLiteral("S"));
        m_kb->terminalKey(QStringLiteral("Space"));
        m_kb->pressShift();
        m_kb->terminalChar(QStringLiteral("1"), QStringLiteral("!"));
        QCOMPARE(m_kb->shiftState(), 0); // one-shot
        QCOMPARE(text(), QStringLiteral("ls !"));
        QVERIFY(m_kb->suggestions().join(QString()).isEmpty());

        m_kb->pressModifier(QStringLiteral("ctrl"));
        QCOMPARE(m_kb->ctrlState(), 1);
        m_kb->terminalChar(QStringLiteral("c"), QStringLiteral("C"));
        QCOMPARE(m_kb->ctrlState(), 0);
        m_kb->pressModifier(QStringLiteral("ctrl"));
        m_kb->pressShift();
        m_kb->terminalChar(QStringLiteral("v"), QStringLiteral("V"));
        m_kb->terminalKey(QStringLiteral("Up"));
        QCOMPARE(text(), QStringLiteral("ls ![Ctrl+C][Ctrl+Shift+V][Up]"));

        m_kb->pressModifier(QStringLiteral("alt"));
        m_kb->pressModifier(QStringLiteral("alt")); // double tap: locked
        QCOMPARE(m_kb->altState(), 2);
        m_kb->terminalKey(QStringLiteral("Left"));
        m_kb->terminalKey(QStringLiteral("Left"));
        QVERIFY(text().endsWith(QStringLiteral("[Alt+Left][Alt+Left]")));

        m_kb->toggleTerminal();
        QCOMPARE(m_kb->page(), QStringLiteral("letters"));
        QCOMPARE(m_kb->altState(), 0); // modifiers don't leak out
    }

    void terminalFieldsSwitchByThemselves()
    {
        m_sink->setContentType(0, TextSink::PurposeTerminal);
        QCoreApplication::processEvents();
        QCOMPARE(m_kb->page(), QStringLiteral("terminal"));
        m_sink->setContentType(0, TextSink::PurposeNormal);
        QCoreApplication::processEvents();
        QCOMPARE(m_kb->page(), QStringLiteral("letters"));
    }

    void typesBothLanguagesWithoutSwitching()
    {
        QVERIFY(m_kb->multilingual());
        QCOMPARE(m_kb->languageName(), QStringLiteral("Norsk · English"));
        // Norwegian, an English correction, and words valid in one
        // language that the other would "correct" (og→of, the).
        tap(QStringLiteral("jeg vet fprdi "));
        tap(QStringLiteral("teh keyboatd "));
        tap(QStringLiteral("og the "));
        QCOMPARE(text(), QStringLiteral("Jeg vet fordi the keyboard og the "));
    }

    void leansTowardsTheLastLanguage()
    {
        tap(QStringLiteral("the keyboard "));
        QCOMPARE(m_kb->wordLanguage(), QStringLiteral("en_US"));
        tap(QStringLiteral("kjore "));
        QCOMPARE(text(), QStringLiteral("The keyboard kjøre "));
        QCOMPARE(m_kb->wordLanguage(), QStringLiteral("nb"));
    }

    void oneLanguageAtATimeWhenOff()
    {
        m_kb->setMultilingual(false);
        QCOMPARE(m_kb->languageName(), QStringLiteral("Norsk"));
        tap(QStringLiteral("jeg vet "));
        tap(QStringLiteral("og "));
        QCOMPARE(text(), QStringLiteral("Jeg vet og "));
    }

    void switchesLanguage()
    {
        m_kb->setMultilingual(false);
        m_kb->nextLanguage();
        QCOMPARE(m_kb->language(), QStringLiteral("en_US"));
        QCOMPARE(m_kb->layout(), QStringLiteral("en"));
        tap(QStringLiteral("teh "));
        QCOMPARE(text(), QStringLiteral("The "));
    }
};

QTEST_GUILESS_MAIN(ControllerTest)
#include "controller_test.moc"
