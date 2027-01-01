// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QFileSystemWatcher>
#include <QSocketNotifier>
#include <QVariantMap>

// One private, short-lived sample per device. No service is started here.
// A pending deadline uses CLOCK_BOOTTIME so sleep consumes the sample's lifetime.
class ChargeFeed final : public QObject {
    Q_OBJECT
public:
    explicit ChargeFeed(QObject *parent = nullptr);
    ~ChargeFeed() override;
    QString directory();
    bool arm(qint64 when);
    static qint64 now();
    static void merge(const QString &dir, const QString &usb, QVariantMap &pad,
                      qint64 nowMs, qint64 &expires);
signals:
    void updated();
private:
    QFileSystemWatcher watch;
    int timer = -1;
    QSocketNotifier *expiry = nullptr;
};
