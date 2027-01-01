// SPDX-License-Identifier: GPL-2.0-or-later
#include "PadSource.h"
#include <QDir>
#include <QCoreApplication>
#include <QProcessEnvironment>

#include <QFile>
#include <QMap>
#include <algorithm>
#include <cerrno>
#include <linux/input-event-codes.h>

namespace {
QByteArray field(const QString &dir, const QString &name) {
    QFile f(dir + '/' + name);
    if (!f.open(QIODevice::ReadOnly)) return {};
    return f.read(512).trimmed();
}

// Static capabilities only. Linux prints high words first, without padding.
bool capability(const QByteArray &bits, int code) {
    constexpr int width = 8 * sizeof(unsigned long);
    const auto parts = bits.split(' ');
    const int i = parts.size() - 1 - code / width;
    if (i < 0) return false;
    bool ok = false;
    const auto mask = parts[i].toULong(&ok,16);
    return ok && (mask & (1UL << (code % width)));
}

QString owner(QString path, const QString &base, bool bluetooth) {
    while (path.startsWith(base + "/devices/")) {
        // Never associate two Bluetooth controllers through their USB adapter.
        if (bluetooth) {
            if (QFileInfo(path + "/subsystem").canonicalFilePath().endsWith("/bus/hid")) return path;
        } else if (QFileInfo::exists(path + "/idVendor")) return path;
        path.truncate(path.lastIndexOf('/'));
    }
    return {};
}

int battery(const QString &device, bool bluetooth, const QString &sys, const QFileInfoList &supplies,
            bool sony, bool &found) {
    int result = -1;
    for (const auto &entry : supplies) {
        const auto path = entry.canonicalFilePath();
        if (!path.startsWith(device + '/') || owner(path,sys,bluetooth) != device ||
            field(path,"type") != "Battery") continue;
        if (found) return -1;
        found = true;
        if (QFileInfo::exists(path+"/present") && field(path,"present") != "1") return -1;
        // hid-playstation can report 100 before its first packet or 0 on a fault.
        const auto status = field(path,"status");
        if ((sony || QFileInfo::exists(path+"/status")) &&
            status != "Charging" && status != "Discharging" && status != "Full") return -1;
        const auto raw = field(path,"capacity");
        bool valid = false;
        int n = raw.toInt(&valid);
        if (status == "Full" && n != 100) return -1;
        if (valid && n >= 0 && n <= 100 && QByteArray::number(n) == raw) result = n;
    }
    return result;
}

// Check a cached sysfs usage page, never a descriptor from a raw device.
// A dongle and a cable can have the same VID:PID. Neither is a BT pad.
bool dongle(const QString &usb) {
    for (const auto &iface : QDir(usb).entryInfoList({"*:*"},QDir::Dirs|QDir::NoSymLinks))
        for (const auto &hid : QDir(iface.filePath()).entryInfoList({"0003:37D7:2401.*"},QDir::Dirs|QDir::NoSymLinks))
            if (field(hid.filePath(),"report_descriptor").startsWith(QByteArray::fromHex("06eeff"))) return true;
    return false;
}
}

Pads::State Pads::snapshot(const QString &sys, const QString &dir, qint64 nowMs, qint64 *deadline) {
    if (deadline) *deadline = 0;
    qint64 expires = 0;
    const QDir inputs(sys + "/class/input");
    if (!inputs.isReadable()) return {};
    QMap<QString, QVariantMap> devices;
    int nPad=0, nMouse=0, missing=0;
    const auto supplies = QDir(sys + "/class/power_supply").entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const auto &input : inputs.entryInfoList({"input*"}, QDir::Dirs, QDir::Unsorted)) {
        const auto path = input.canonicalFilePath();
        if (!path.startsWith(sys + "/devices/") ||
            !QFileInfo::exists(path+"/capabilities/key") ||
            QDir(path).entryList({"event*"}, QDir::Dirs).isEmpty()) continue;
        const auto bus = field(path,"id/bustype");
        const bool bt = bus == "0005";
        if (!bt && bus != "0003") continue;
        const auto root = owner(path,sys,bt);
        if (root.isEmpty() || devices.contains(root)) continue;
        auto vid = field(path,"id/vendor");
        auto pid = field(path,"id/product");
        if (!bt && (field(root,"idVendor") != vid || field(root,"idProduct") != pid)) continue;
        const bool receiver = !bt && vid=="3554" && pid=="f50d" &&
            field(root,"product")=="LAMZU Pro 1K Receiver" &&
            !QDir(path).entryList({"mouse*"},QDir::Dirs).isEmpty();
        if (!receiver && !capability(field(path,"capabilities/key"),BTN_GAMEPAD)) continue;
        // A 1K receiver identifies a transport. The host chooses the user's mouse model.
        QString model = receiver ? "lamzu" : "generic";
        if (!bt && vid == "37d7" && pid == "2401" && field(root,"product") == "Flydigi Vader 5 Pro")
            model = "vader";
        else if (vid == "054c" && (pid == "0ce6" || pid == "0df2"))
            model = pid == "0ce6" ? "dual" : "edge";
        bool hasSupply = false;
        const int percent = battery(root,bt,sys,supplies,model=="dual" || model=="edge",hasSupply);
        const bool wireless = receiver || (model=="vader" && dongle(root));
        QVariantMap data={{"kind",model},{"bus",bt ? "BT" : "USB"},{"battery",percent}};
        // The user identified a single Pro 1K receiver as their Thorn.
        // USB presence alone is not evidence that the wireless mouse is awake.
        if (wireless && percent < 0) data.insert("receiverOnly",true);
        if (wireless && percent >= 0) data.insert("bus","2.4G");
        if (model=="lamzu") ++nMouse;
        if (model=="vader") ++nPad;
        if (!hasSupply) {
            if (model=="lamzu") missing |= 2;
            if (model=="vader" && !wireless && !bt) missing |= 1;
            ChargeFeed::merge(dir,root,data,nowMs,expires);
        }
        // Input index only, never expose Bluetooth addresses or serials. Volatile on unplug.
        if (model=="dual") data.insert("handle",input.fileName());
        devices.insert(root,data);
    }
    State result{true,{}};
    result.missing = missing & ((nMouse==1 ? 2 : 0) | (nPad==1 ? 1 : 0));
    // Keep a known pair together even if another, unrecognised pad is plugged in.
    for (auto kind : {"vader","dual","lamzu","edge","generic"})
        for (const auto &pad : devices)
            if (pad["kind"].toString() == kind) result.pads.append(pad);
    if (deadline) *deadline = expires;
    return result;
}

PadSource::PadSource(QObject *parent) : QObject(parent) {
    connect(&mice,&BluetoothMice::updated,this,&PadSource::refresh);
    poll.setSingleShot(true);
    poll.setTimerType(Qt::PreciseTimer);
    watchdog.setSingleShot(true);
    watchdog.setInterval(16000);
    connect(&poll,&QTimer::timeout,this,&PadSource::readStatus);
    connect(&watchdog,&QTimer::timeout,&worker,&QProcess::kill);
    connect(&worker,&QProcess::finished,this,[this](int,QProcess::ExitStatus) { complete(); });
    connect(&worker,&QProcess::errorOccurred,this,[this](QProcess::ProcessError e) {
        if (e==QProcess::FailedToStart) complete();
    });
    settle.setSingleShot(true);
    settle.setInterval(125);
    connect(&settle, &QTimer::timeout, this, &PadSource::refresh);
    connect(&feed, &ChargeFeed::updated, this, [this] {
        if (!settle.isActive()) settle.start();
    });
    context = udev_new();
    if (context) monitor = udev_monitor_new_from_netlink(context, "udev");
    if (monitor && udev_monitor_filter_add_match_subsystem_devtype(monitor,"input",nullptr) == 0 &&
        udev_monitor_filter_add_match_subsystem_devtype(monitor,"power_supply",nullptr) == 0 &&
        udev_monitor_enable_receiving(monitor) == 0 && udev_monitor_get_fd(monitor) >= 0) {
        reader = new QSocketNotifier(udev_monitor_get_fd(monitor), QSocketNotifier::Read, this);
        connect(reader, &QSocketNotifier::activated, this, &PadSource::drain);
    }
    refresh();
}
PadSource::~PadSource() {
    worker.disconnect(this);
    if (worker.state()!=QProcess::NotRunning) worker.kill();
    delete reader;
    if (monitor) udev_monitor_unref(monitor);
    if (context) udev_unref(context);
}
void PadSource::drain() {
    for (;;) {
        errno = 0;
        auto event = udev_monitor_receive_device(monitor);
        if (!event) {
            if (errno == EINTR) continue;
            if (errno == ENOBUFS) settle.start();
            else if (errno && errno != EAGAIN && errno != EWOULDBLOCK) {
                reader->setEnabled(false);
                reader->deleteLater();
                reader = nullptr;
                emit changed();
            }
            break;
        }
        // Only the subsystem/action of a topology or battery change is used.
        const QByteArray action(udev_device_get_action(event));
        if (action == "add" || action == "remove" || action == "change" ||
            action == "move" || action == "bind" || action == "unbind") {
            if (!settle.isActive()) settle.start();
        }
        udev_device_unref(event);
    }
}
void PadSource::refresh() {
    qint64 deadline = 0;
    auto next = Pads::snapshot("/sys",feed.directory(),ChargeFeed::now(),&deadline);
    if (!feed.arm(deadline) && deadline) next = Pads::snapshot();
    next.pads.append(mice.list());
    if (next == state) return;
    state = next;
    schedule();
    emit changed();
}

void PadSource::setVisibleDevices(int mask) {
    mask &= 3;
    if (mask==shown) return;
    shown=mask;
    schedule();
    emit visibilityChanged();
}
// RC only displays passive device information from the OS.
void PadSource::schedule() { requested=0; poll.stop(); }
void PadSource::readStatus() {}
void PadSource::complete() {
    if (!running) return;
    watchdog.stop();
    const int previous=running;
    running=0;
    const auto delay=worker.readAllStandardOutput().trimmed().toInt();
    if (requested) poll.start(previous!=requested ? 650 : (delay>=1000 && delay<=62500 ? delay : 62000));
    if (!settle.isActive()) settle.start();
}
