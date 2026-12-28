#include <KQuickConfigModule>
#include <KPluginFactory>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QStandardPaths>

class SaikoT1Module final : public KQuickConfigModule
{
    Q_OBJECT
    Q_PROPERTY(bool hasGlassPreview READ hasGlassPreview CONSTANT)
    Q_PROPERTY(QString updateStatus READ updateStatus NOTIFY updateChanged)
    Q_PROPERTY(QString availableVersion READ availableVersion NOTIFY updateChanged)
    Q_PROPERTY(bool checkingUpdates READ checkingUpdates NOTIFY updateChanged)
    QProcess updater;
    QJsonObject release;
    QString status;
    bool busy = false;

    void readUpdates()
    {
        while (updater.canReadLine()) {
            const auto data = QJsonDocument::fromJson(updater.readLine()).object();
            if (data.contains("progress")) {
                status = tr("Загрузка установщика — %1%").arg(data["progress"].toInt());
                Q_EMIT updateChanged();
            } else {
                release = data;
            }
        }
    }

public:
    QString updateStatus() const { return status; }
    QString availableVersion() const { return release["version"].toString(); }
    bool checkingUpdates() const { return busy; }
    Q_INVOKABLE void checkUpdates()
    {
        if (busy) return;
        const auto data = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
        QStringList args{"-I", "-B", data + "/saiko-t1/desktop/update.py"};
        if (availableVersion().isEmpty()) {
            args << "--latest";
            status = tr("Проверяю выпуски на GitHub…");
        } else {
            args << "--download" << availableVersion() << release["digest"].toString()
                 << QString::number(release["size"].toInteger());
            status = tr("Подготовка к загрузке…");
        }
        release = {};
        busy = true;
        Q_EMIT updateChanged();
        updater.start("/usr/bin/python3", args);
    }
    bool hasGlassPreview() const
    {
        return QFileInfo(QStringLiteral(":/kcm/kcm_saikot1/preview.frag.qsb")).size() > 0;
    }
    SaikoT1Module(QObject *parent, const KPluginMetaData &data) : KQuickConfigModule(parent, data)
    {
        setButtons(Default);
        QFile metadata(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
                       + "/plasma/look-and-feel/org.saiko.t1.dark/metadata.json");
        if (metadata.open(QIODevice::ReadOnly)) {
            const auto version = QJsonDocument::fromJson(metadata.readAll()).object()["KPlugin"].toObject()["Version"].toString();
            if (!version.isEmpty()) status = tr("Установлена %1. Проверка выполняется по запросу через GitHub.").arg(version);
        }
        connect(&updater, &QProcess::readyReadStandardOutput, this, &SaikoT1Module::readUpdates);
        connect(&updater, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
            if (error == QProcess::FailedToStart) {
                busy = false;
                status = tr("Не удалось запустить Python для проверки обновлений.");
                Q_EMIT updateChanged();
            }
        });
        connect(&updater, &QProcess::finished, this, [this](int code, QProcess::ExitStatus exit) {
            readUpdates();
            busy = false;
            if (code != 0 || exit != QProcess::NormalExit || release.isEmpty()) {
                release = {};
                status = tr("Не удалось получить или проверить выпуск. Повторите попытку или скачайте его с GitHub.");
            } else if (release.contains("file")) {
                const auto file = release["file"].toString();
                status = QProcess::startDetached("/usr/bin/bash", {file, "--gui"})
                    ? tr("Файл проверен. Подтвердите обновление в окне установщика.")
                    : tr("Не удалось открыть установщик.");
                release = {};
            } else if (!availableVersion().isEmpty()) {
                status = tr("Установлена %1. Загрузить %2 МиБ и открыть установщик.")
                    .arg(release["installed"].toString()).arg((release["size"].toInteger()+1048575)/1048576);
            } else {
                status = tr("Установлена %1. Новых выпусков нет.").arg(release["installed"].toString());
            }
            Q_EMIT updateChanged();
        });
    }
    void defaults() override { Q_EMIT confirmReset(); }
Q_SIGNALS:
    void confirmReset();
    void updateChanged();
};
K_PLUGIN_CLASS_WITH_JSON(SaikoT1Module, "kcm_saikot1.json")
#include "module.moc"
