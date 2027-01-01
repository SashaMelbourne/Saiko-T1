// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "ChargeFeed.h"
#include "BluetoothMice.h"
#include <QObject>
#include <QSocketNotifier>
#include <QTimer>
#include <QProcess>
#include <QVariantList>
#include <libudev.h>

namespace Pads {
struct State {
    bool available = false;
    QVariantList pads;
    int missing = 0;
    bool operator==(const State &) const = default;
};
State snapshot(const QString &sys = QStringLiteral("/sys"), const QString &dir = {},
               qint64 nowMs = ChargeFeed::now(), qint64 *deadline = nullptr);
}

// Instantiate only for a mounted HUD. No input/HID file descriptors.
class PadSource : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY changed FINAL)
    Q_PROPERTY(QVariantList pads READ pads NOTIFY changed FINAL)
    Q_PROPERTY(int visibleDevices READ visibleDevices WRITE setVisibleDevices NOTIFY visibilityChanged FINAL)
    Q_PROPERTY(bool watching READ watching NOTIFY changed FINAL)
public:
    explicit PadSource(QObject *parent = nullptr);
    ~PadSource() override;
    bool available() const { return state.available; }
    QVariantList pads() const { return state.pads; }
    bool watching() const { return reader != nullptr; }
    int visibleDevices() const { return shown; }
    void setVisibleDevices(int mask);
    Q_INVOKABLE void refresh();
signals:
    void changed();
    void visibilityChanged();
private:
    void drain();
    void schedule();
    void readStatus();
    void complete();
    int shown = 0;
    int requested = 0;
    int running = 0;
    QTimer poll, watchdog;
    QProcess worker;
    Pads::State state;
    udev *context = nullptr;
    udev_monitor *monitor = nullptr;
    QSocketNotifier *reader = nullptr;
    QTimer settle;
    ChargeFeed feed;
    BluetoothMice mice;
};
