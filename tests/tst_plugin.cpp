#include <QtTest>
#include <QFile>
#include <QSettings>
#include <QTemporaryDir>
#include "core/plugin_system/ModuleManager.h"

using namespace nexus;

class TstPlugin : public QObject {
    Q_OBJECT
    QTemporaryDir tmp_;
    QString dir_;
private slots:
    void initTestCase() {
        QCoreApplication::setOrganizationName("NexusStudioTest");
        QCoreApplication::setApplicationName("tst_plugin");
        QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, tmp_.path());
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, tmp_.path());
        QSettings().clear();
        dir_ = tmp_.filePath("plugins");
        QDir().mkpath(dir_);
        const QString src = QStringLiteral(NEXUS_TEST_PLUGIN);
        QVERIFY2(QFile::exists(src), qPrintable(src));
        QVERIFY(QFile::copy(src, dir_ + "/" + QFileInfo(src).fileName()));
    }
    void unsignedPluginIsNotLoadedWithoutPermission() {
        ModuleManager mm;
        auto r = mm.scanPlugins(dir_);
        QCOMPARE(r.size(), 1);
        QVERIFY(!r[0].trusted);
        QCOMPARE(mm.modules().size(), size_t(0));       // код плагина не выполнялся
    }
    void trustedPluginLoadsAndRegistersTool() {
        ModuleManager mm;
        const QString sha = ModuleManager::fileSha256(QDir(dir_).entryInfoList({"*.so", "*.dll"}, QDir::Files).first().absoluteFilePath());
        QVERIFY(!sha.isEmpty());
        ModuleManager::setTrusted(sha, true);
        auto r = mm.scanPlugins(dir_);
        QCOMPARE(r.size(), 1);
        QVERIFY2(r[0].state == "Загружен", qPrintable(r[0].state));
        QCOMPARE(mm.modules().size(), size_t(1));
        auto tools = mm.enabledTools();
        QCOMPARE(tools.size(), 1);
        QCOMPARE(tools[0].id, QString("example_star"));
        EditorContext ctx; Document doc(40, 40); ctx.setDocument(&doc);
        ctx.setForeground(Qt::red); ctx.brush.size = 4;
        auto tool = tools[0].factory(ctx);
        ToolEvent e; e.pos = {20, 20}; e.button = Qt::LeftButton;
        tool->press(e);
        QCOMPARE(doc.cel(0, doc.currentLayerId()).convertToFormat(QImage::Format_ARGB32).pixel(20, 20), qRgb(255, 0, 0));
        ModuleManager::setTrusted(sha, false);
    }
    void modifiedFileLosesTrust() {
        const QString f = QDir(dir_).entryInfoList({"*.so", "*.dll"}, QDir::Files).first().absoluteFilePath();
        const QString before = ModuleManager::fileSha256(f);
        ModuleManager::setTrusted(before, true);
        QFile file(f); QVERIFY(file.open(QIODevice::Append)); file.write("tampered"); file.close();
        QVERIFY(ModuleManager::fileSha256(f) != before);
        ModuleManager mm;
        auto r = mm.scanPlugins(dir_);
        QVERIFY(!r[0].trusted);                         // изменённый файл больше не доверенный
        QCOMPARE(mm.modules().size(), size_t(0));
    }
};
QTEST_MAIN(TstPlugin)
#include "tst_plugin.moc"
