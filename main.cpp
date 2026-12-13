#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QFile>
#include <QSettings>

#include "core/application/RecoveryManager.h"

#include "ui/main_window/MainWindow.h"
#include "ui/main_window/Theme.h"

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    // Портативный режим: файл portable.flag рядом с exe → настройки и автосохранение лежат в папке data рядом с программой.
    if (QFile::exists(QApplication::applicationDirPath() + "/portable.flag")) {
        const QString data = QApplication::applicationDirPath() + "/data";
        QDir().mkpath(data);
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, data);
        nexus::RecoveryManager::portableDir() = data + "/autosave";
    }
    QApplication::setOrganizationName("NexusStudio");
    QApplication::setApplicationName("NEXUS Studio");
    QApplication::setApplicationVersion(NEXUS_VERSION);
    {
        QFile f(":/themes/dark.qss");
        nexus::ui::applyDarkTheme(app, f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString());
    }

    QCommandLineParser parser;
    parser.setApplicationDescription("NEXUS Studio — растровый редактор и покадровая анимация");
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addPositionalArgument("file", "Проект .nexus или изображение для открытия", "[file]");
    parser.process(app);

    nexus::ui::MainWindow w;
    w.show();
    const QStringList args = parser.positionalArguments();
    if (!args.isEmpty()) w.openPath(args.first());
    else w.newDocument(800, 600, 12, false);
    return app.exec();
}
