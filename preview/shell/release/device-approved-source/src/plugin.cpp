// SPDX-License-Identifier: GPL-2.0-or-later
#include "PadSource.h"
#include <QQmlExtensionPlugin>
#include <qqml.h>

class DevicesPlugin final : public QQmlExtensionPlugin {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID QQmlExtensionInterface_iid)
public:
    void registerTypes(const char *uri) override {
        qmlRegisterType<PadSource>(uri,1,0,"PadSource");
    }
};
#include "plugin.moc"
