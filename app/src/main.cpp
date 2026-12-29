// SPDX-License-Identifier: GPL-3.0-or-later
//
// driftwood-keyboard: run by KWin as Plasma's on-screen keyboard, or with
// --preview as an ordinary window with a pretend text field, for trying the
// keyboard without making it the system keyboard.

#include "controller.h"
#include "localsink.h"
#include "panel.h"

#include <QCommandLineParser>
#include <QDir>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QSettings>
#include <QStandardPaths>

#include <cstdio>

#if DRIFTWOOD_HAVE_PANEL
#include "imsink.h"
#include "wayland/inputpanel.h"
#endif

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("keyboard"));
    app.setOrganizationName(QStringLiteral("driftwood"));
    app.setApplicationDisplayName(QStringLiteral("DriftWood"));
    app.setApplicationVersion(QStringLiteral(DRIFTWOOD_VERSION));
    app.setDesktopFileName(QStringLiteral("io.github.aurora_stfm.DriftWood"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("An AOSP-style on-screen keyboard for Plasma"));
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption preview(QStringLiteral("preview"), QStringLiteral("Run as a normal window with a test text field."));
    QCommandLineOption theme(QStringLiteral("theme"),
                             QStringLiteral("Preview only: use Breeze colours instead of the system's (light or dark)."),
                             QStringLiteral("light|dark"));
    QCommandLineOption accent(QStringLiteral("accent"), QStringLiteral("Preview only: accent colour."), QStringLiteral("#rrggbb"));
    QCommandLineOption width(QStringLiteral("width"), QStringLiteral("Preview only: window width."), QStringLiteral("pixels"), QStringLiteral("1440"));
    QCommandLineOption screenshot(QStringLiteral("screenshot"),
                                  QStringLiteral("Preview only: save the window to a PNG file and quit."), QStringLiteral("file"));
    QCommandLineOption type(QStringLiteral("type"), QStringLiteral("Preview only: type this text into the test field first."), QStringLiteral("text"));
    QCommandLineOption page(QStringLiteral("page"), QStringLiteral("Preview only: start on a page (letters, symbols, emoji, terminal)."), QStringLiteral("page"));
    parser.addOptions({preview, theme, accent, width, screenshot, type, page});
    parser.process(app);

    const bool previewMode = parser.isSet(preview) || parser.isSet(screenshot);

    // Dictionaries: $DRIFTWOOD_DICTIONARIES, the build tree, then the
    // installed ones (/usr/share/driftwood/dictionaries and the like).
    QStringList dictionaryDirs;
    const QString envDir = qEnvironmentVariable("DRIFTWOOD_DICTIONARIES");
    if (!envDir.isEmpty()) {
        dictionaryDirs << envDir;
    }
    dictionaryDirs << QStringLiteral(DRIFTWOOD_BUILD_DICTIONARIES);
    for (const QString &dir : QStandardPaths::standardLocations(QStandardPaths::GenericDataLocation)) {
        dictionaryDirs << QDir(dir).filePath(QStringLiteral("driftwood/dictionaries"));
    }

    TextSink *sink = nullptr;
    LocalSink *localSink = nullptr;
    if (previewMode) {
        sink = localSink = new LocalSink(&app);
    } else {
#if DRIFTWOOD_HAVE_PANEL
        if (QGuiApplication::platformName() != QLatin1String("wayland")) {
            std::fprintf(stderr, "driftwood-keyboard needs a Wayland session (or use --preview).\n");
            return 1;
        }
        sink = new ImSink(&app);
#else
        std::fprintf(stderr, "This build has no Wayland input panel support (Qt is older than 6.5). Use --preview.\n");
        return 1;
#endif
    }

    QSettings settings;
    KeyboardController controller(sink, &settings, dictionaryDirs);
    Panel panel;

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("controller"), &controller);
    engine.rootContext()->setContextProperty(QStringLiteral("panel"), &panel);
    engine.rootContext()->setContextProperty(QStringLiteral("textField"), localSink);
    engine.rootContext()->setContextProperty(QStringLiteral("previewMode"), previewMode);
    engine.rootContext()->setContextProperty(QStringLiteral("previewTheme"), parser.value(theme));
    engine.rootContext()->setContextProperty(QStringLiteral("previewAccent"), parser.value(accent));
    engine.rootContext()->setContextProperty(QStringLiteral("previewWidth"), parser.value(width).toInt());

    QObject::connect(&engine, &QQmlApplicationEngine::objectCreated, &app, [&](QObject *object) {
        auto *window = qobject_cast<QQuickWindow *>(object);
        if (!window) {
            QCoreApplication::exit(1);
            return;
        }
        panel.setWindow(window);
        if (previewMode) {
            window->show();
            return;
        }
#if DRIFTWOOD_HAVE_PANEL
        if (!initInputPanel(window)) {
            std::fprintf(stderr,
                         "KWin didn't offer the input panel. DriftWood has to be started by KWin: choose it in "
                         "System Settings > Keyboard > Virtual Keyboard. To try it without that, use --preview.\n");
            QCoreApplication::exit(1);
            return;
        }
        // Shown while a text field has focus, unless the user hid it.
        auto update = [&controller, &panel, window] {
            window->setVisible(controller.active() && !panel.hiddenByUser());
        };
        QObject::connect(&controller, &KeyboardController::activeChanged, window, [&panel, update] {
            panel.setHiddenByUser(false);
            update();
        });
        QObject::connect(&controller, &KeyboardController::hideRequested, window, [&panel, update] {
            panel.setHiddenByUser(true);
            update();
        });
        update();
#endif
    });
    engine.load(QUrl(QStringLiteral("qrc:/qt/qml/DriftWood/qml/Main.qml")));
    if (engine.rootObjects().isEmpty()) {
        return 1;
    }

    if (parser.isSet(page) && localSink) {
        controller.setPage(parser.value(page));
    }
    if (parser.isSet(type) && localSink) {
        for (const QString &ch : parser.value(type).split(QString(), Qt::SkipEmptyParts)) {
            if (controller.page() == QLatin1String("terminal")) {
                controller.terminalChar(ch, QString());
            } else if (ch == QLatin1String(" ")) {
                controller.space();
            } else {
                controller.typeChar(ch.toLower());
            }
            QCoreApplication::processEvents();
        }
    }
    if (parser.isSet(screenshot)) {
        panel.screenshotLater(parser.value(screenshot));
    }
    return app.exec();
}
