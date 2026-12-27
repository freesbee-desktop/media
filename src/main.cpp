#include "media_controller.h"

#include <freesbee/application.h>

#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDir>
#include <QGuiApplication>
#include <QIcon>
#include <QLocale>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QTranslator>
#include <QWindow>

namespace {

bool loadTranslation(QTranslator &translator)
{
    const QLocale loc = QLocale::system();
    const QStringList dirs = {
        QStringLiteral(MEDIA_BUILD_TRANSLATIONS),
        QStringLiteral(MEDIA_INSTALL_TRANSLATIONS),
        QCoreApplication::applicationDirPath() + QStringLiteral("/translations"),
    };
    for (const QString &dir : dirs) {
        if (!QDir(dir).exists())
            continue;
        if (translator.load(loc, QStringLiteral("freesbee-media"), QStringLiteral("_"), dir))
            return true;
    }
    return false;
}

} // namespace

int main(int argc, char *argv[])
{
#if FREESBEE_MEDIA_HAS_MPV
    // libmpv's OpenGL render API requires the Qt Quick OpenGL backend.
    QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);
#endif

    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("freesbee-media"));
    app.setApplicationVersion(QStringLiteral(MEDIA_VERSION));
    app.setOrganizationName(QStringLiteral("Freesbee"));
    app.setDesktopFileName(QStringLiteral("freesbee-media"));
    app.setWindowIcon(QIcon(QStringLiteral(":/qt/qml/Freesbee/Media/assets/icons/freesbee-media.svg")));

    QTranslator translator;
    if (loadTranslation(translator))
        app.installTranslator(&translator);

    app.setApplicationDisplayName(QCoreApplication::translate("main", "Media"));

    QCommandLineParser parser;
    parser.setApplicationDescription(
        QCoreApplication::translate("main", "Play video and audio files on Freesbee."));
    parser.addHelpOption();
    parser.addVersionOption();

    QCommandLineOption demoOpt(
        QStringLiteral("demo"),
        QCoreApplication::translate("main", "Run with a sample video in playback view."));
    QCommandLineOption demoAudioOpt(
        QStringLiteral("demo-audio"),
        QCoreApplication::translate("main", "Run in compact audio player mode with sample tags."));
    QCommandLineOption demoEmptyOpt(
        QStringLiteral("demo-empty"),
        QCoreApplication::translate("main", "Run on the welcome screen with sample recent files."));
    QCommandLineOption darkOpt(
        QStringLiteral("dark"),
        QCoreApplication::translate("main", "Start in dark mode."));

    parser.addOption(demoOpt);
    parser.addOption(demoAudioOpt);
    parser.addOption(demoEmptyOpt);
    parser.addOption(darkOpt);
    parser.addPositionalArgument(
        QStringLiteral("file"),
        QCoreApplication::translate("main", "Video or audio file to open."));
    parser.process(app);

    MediaController::DemoPreset preset = MediaController::DemoPreset::None;
    if (parser.isSet(demoAudioOpt))
        preset = MediaController::DemoPreset::Audio;
    else if (parser.isSet(demoEmptyOpt))
        preset = MediaController::DemoPreset::Empty;
    else if (parser.isSet(demoOpt))
        preset = MediaController::DemoPreset::Video;

    const bool startDark = parser.isSet(darkOpt);
    const QStringList posArgs = parser.positionalArguments();
    const QString initialFile = posArgs.isEmpty() ? QString() : posArgs.first();

    MediaController controller(preset, startDark, initialFile);

    QQmlApplicationEngine engine;
    Freesbee::prepareEngine(engine);

    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        []() { QCoreApplication::exit(1); },
        Qt::QueuedConnection);

    engine.setInitialProperties({{QStringLiteral("controller"), QVariant::fromValue(&controller)}});
    engine.loadFromModule(QStringLiteral("Freesbee.Media"), QStringLiteral("Main"));
    if (!engine.rootObjects().isEmpty())
        controller.setWindow(qobject_cast<QWindow *>(engine.rootObjects().constFirst()));

    return app.exec();
}
