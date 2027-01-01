// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QtCore/QObject>
#include <QtCore/QTimer>
#include <QtCore/QVariant>
#include <QtDBus/QDBusConnection>
#include <QtDBus/QDBusObjectPath>
#include <QtDBus/QDBusServiceWatcher>
#include <QtDBus/QDBusMessage>
#include <functional>

// Standard system bus properties only. A key lives in memory until disconnect.
// Neither a BlueZ object path nor a serial number is passed to the QML view.
class BluetoothMice final : public QObject {
    Q_OBJECT
public:
    explicit BluetoothMice(QObject *parent=nullptr);
    QVariantList list() const { return rows; }
    static QVariantMap decode(const QVariantMap &values);
signals:
    void updated();
    void settled();
private slots:
    void deviceEvent(const QDBusObjectPath &path);
    void properties(const QString &iface, const QVariantMap &values, const QStringList &invalid,
                    const QDBusMessage &message);
private:
    using Receiver=std::function<void(const QVariant &)>;
    void change();
    void scan();
    void finish();
    void get(const QString &service,const QString &path,const QString &iface,const QString &name,Receiver done);
    void propertyGroup(const QString &path);
    void confirm(const QString &path,const QString &native);
    QDBusConnection bus;
    QDBusServiceWatcher services;
    QTimer settle;
    QMap<QString,QVariantMap> pending;
    QMap<QString,int> handles;
    QVariantList rows;
    int serial = 0, outstanding=0;
    bool again = false;
};
