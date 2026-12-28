// SPDX-License-Identifier: GPL-2.0-or-later
// Temporary Qt search directory for a KWin session that predates installation.
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QQmlExtensionPlugin>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtQml/qqml.h>

class GlassDirectory : public QObject
{
    Q_OBJECT
    QTemporaryDir root{QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation)
                       + QStringLiteral("/saikot1-glass-XXXXXX")};
    bool registered = false;

public:
    GlassDirectory()
    {
        // Expose only our own effect. Do not change discovery of styles, image
        // codecs, platform plugins, or other effects installed by the user.
        const QString file = QStringLiteral("kwin/effects/plugins/saikot1glass.so");
        const QFileInfo plugin(QDir::homePath() + QStringLiteral("/.local/lib/qt6/plugins/") + file);
        if (!root.isValid() || !plugin.isFile() || plugin.isSymLink()
            || !QDir().mkpath(root.filePath(QStringLiteral("kwin/effects/plugins")))
            || !QFile::link(plugin.filePath(), root.filePath(file))) {
            return;
        }
        QCoreApplication::addLibraryPath(root.path());
        registered = true;
    }

    ~GlassDirectory() override
    {
        if (registered && !QCoreApplication::closingDown()) {
            QCoreApplication::removeLibraryPath(root.path());
        }
    }
};

class SaikoT1Discovery : public QQmlExtensionPlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID QQmlExtensionInterface_iid)
public:
    void registerTypes(const char *uri) override
    {
        qmlRegisterType<GlassDirectory>(uri, 1, 0, "GlassDirectory");
    }
};

#include "discovery.moc"
