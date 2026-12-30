// SPDX-License-Identifier: GPL-3.0-or-later
#include "monitor.h"

#ifdef SAMPLE
#include "sample.h"
#endif

#include <QCommandLineParser>
#include <QDBusConnection>
#include <QDBusInterface>
#include <QGuiApplication>
#include <QIcon>
#include <QLocale>
#include <QQmlApplicationEngine>
#include <QQuickImageProvider>
#include <QQuickWindow>
#include <QTranslator>

using namespace Qt::StringLiterals;

class Icons : public QQuickImageProvider
{
public:
    Icons()
        : QQuickImageProvider(Pixmap)
    {
    }
    QPixmap requestPixmap(const QString &id, QSize *size, const QSize &wanted) override
    {
        const QSize side = wanted.isValid() ? wanted : QSize(32, 32);
        const QIcon other = QIcon::fromTheme(u"application-x-executable"_s);
        const QPixmap pixmap = (id.startsWith(u'/') ? QIcon(id) : QIcon::fromTheme(id, other)).pixmap(side, 1);
        *size = pixmap.size();
        return pixmap;
    }
};

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setOrganizationName(u"waldrich-monitor"_s);
    app.setApplicationName(u"waldrich-monitor"_s);
    app.setApplicationVersion(QStringLiteral(APP_VERSION));
    app.setDesktopFileName(QStringLiteral(APP_ID));
    app.setApplicationDisplayName(u"Monitor"_s);
    app.setWindowIcon(QIcon::fromTheme(QStringLiteral(APP_ID), QIcon(u":/icon.svg"_s)));

    QTranslator translator;
    if (translator.load(QLocale(), u"waldrich-monitor"_s, u"_"_s, u":/i18n"_s))
        app.installTranslator(&translator);

    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption page(u"page"_s, QCoreApplication::translate("main", "The page to open: overview, apps or processes"), u"page"_s);
    parser.addOption(page);
    parser.process(app);

#ifdef SAMPLE
    Monitor monitor(std::make_unique<Sample>(), false);
    for (int i = 0; i < Monitor::Span + 2; ++i)
        monitor.step();
#else
    Monitor monitor(std::make_unique<Machine>());
#endif
    QQmlApplicationEngine engine;
    engine.addImageProvider(u"icon"_s, new Icons);
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app, [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.setInitialProperties({{u"monitor"_s, QVariant::fromValue(&monitor)}, {u"page"_s, QStringList{u"apps"_s, u"processes"_s}.contains(parser.value(page)) ? parser.value(page) : u"overview"_s}});
    engine.loadFromModule("WaldrichMonitor", "Main");
    return engine.rootObjects().isEmpty() ? 1 : app.exec();
}
