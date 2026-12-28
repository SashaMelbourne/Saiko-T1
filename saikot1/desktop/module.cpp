#include <KQuickConfigModule>
#include <KPluginFactory>
#include <QFileInfo>

class SaikoT1Module final : public KQuickConfigModule
{
    Q_OBJECT
    Q_PROPERTY(bool hasGlassPreview READ hasGlassPreview CONSTANT)
public:
    bool hasGlassPreview() const
    {
        return QFileInfo(QStringLiteral(":/kcm/kcm_saikot1/preview.frag.qsb")).size() > 0;
    }
    SaikoT1Module(QObject *parent, const KPluginMetaData &data) : KQuickConfigModule(parent, data)
    {
        setButtons(Default);
    }
    void defaults() override { Q_EMIT confirmReset(); }
Q_SIGNALS:
    void confirmReset();
};
K_PLUGIN_CLASS_WITH_JSON(SaikoT1Module, "kcm_saikot1.json")
#include "module.moc"
