// SPDX-License-Identifier: GPL-2.0-or-later
#include "ChargeFeed.h"
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <cerrno>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/timerfd.h>
#include <unistd.h>

namespace {
constexpr qint64 lifetime = 75'000;
bool privateDir(const QString &path) {
    struct stat s{};
    return path.startsWith('/') && QFileInfo(path).canonicalFilePath() == path &&
           ::lstat(QFile::encodeName(path),&s) == 0 && S_ISDIR(s.st_mode) &&
           s.st_uid == geteuid() && (s.st_mode & 07777) == 0700;
}
QJsonObject sample(const QString &dir, const char *name) {
    if (!privateDir(dir)) return {};
    const int root = ::open(QFile::encodeName(dir), O_RDONLY|O_DIRECTORY|O_CLOEXEC|O_NOFOLLOW);
    if (root < 0) return {};
    const int fd = ::openat(root,name,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC|O_NOCTTY);
    ::close(root);
    if (fd < 0) return {};
    struct stat s{};
    char bytes[513];
    ssize_t n = -1;
    if (::fstat(fd,&s) == 0 && S_ISREG(s.st_mode) && s.st_uid == geteuid() &&
        (s.st_mode & 07777) == 0600 && s.st_nlink == 1 && s.st_size > 0 && s.st_size <= 512)
        n = ::read(fd,bytes,sizeof(bytes));
    ::close(fd);
    if (n <= 0 || n != s.st_size) return {};
    return QJsonDocument::fromJson(QByteArray::fromRawData(bytes,n)).object();
}
QString token(const QString &usb) {
    struct stat s{};
    if (::stat(QFile::encodeName(usb), &s) || !S_ISDIR(s.st_mode)) return {};
    QString id = QString::number(s.st_ino);
    for (auto key : {"/busnum","/devnum"}) {
        QFile f(usb + key);
        if (!f.open(QIODevice::ReadOnly)) return {};
        const auto raw = f.read(12).trimmed();
        auto n = raw.toUInt();
        if (!n || n > 65535 || raw != QByteArray::number(n)) return {};
        id += '-' + QString::number(n);
    }
    return id;
}
}

qint64 ChargeFeed::now() {
    timespec t{};
    if (::clock_gettime(CLOCK_BOOTTIME, &t)) return 0;
    return t.tv_sec*1000LL + t.tv_nsec/1000000;
}
ChargeFeed::ChargeFeed(QObject *parent) : QObject(parent) {
    timer = ::timerfd_create(CLOCK_BOOTTIME,TFD_CLOEXEC|TFD_NONBLOCK);
    if (timer < 0) return;
    expiry = new QSocketNotifier(timer,QSocketNotifier::Read,this);
    connect(expiry,&QSocketNotifier::activated,this,[this] {
        uint64_t count;
        if (::read(timer,&count,sizeof(count)) == sizeof(count)) emit updated();
    });
    connect(&watch,&QFileSystemWatcher::directoryChanged,this,&ChargeFeed::updated);
}
ChargeFeed::~ChargeFeed() {
    delete expiry;
    if (timer >= 0) ::close(timer);
}
QString ChargeFeed::directory() {
    if (timer < 0) return {};
    if (!watch.directories().isEmpty()) {
        const auto watched = watch.directories().first();
        if (privateDir(watched)) return watched;
        watch.removePath(watched);
    }
    const auto base = qEnvironmentVariable("XDG_RUNTIME_DIR");
    if (!privateDir(base)) return {};
    const auto path = base + "/saiko-devices-charge";
    if (::mkdir(QFile::encodeName(path),0700) && errno != EEXIST) return {};
    if (!privateDir(path) || !watch.addPath(path)) return {};
    return path;
}
bool ChargeFeed::arm(qint64 when) {
    itimerspec spec{};
    spec.it_value.tv_sec = when/1000;
    spec.it_value.tv_nsec = when%1000*1000000;
    return timer >= 0 && !::timerfd_settime(timer,TFD_TIMER_ABSTIME,&spec,nullptr);
}
void ChargeFeed::merge(const QString &dir, const QString &usb, QVariantMap &pad,
                       qint64 nowMs, qint64 &expires) {
    const auto kind = pad.value("kind").toString();
    const bool mouse = kind == "lamzu";
    if (dir.isEmpty() || nowMs <= 0 || (!mouse && kind != "vader") ||
        pad.value("battery").toInt() >= 0) return;
    const auto o = sample(dir,mouse ? "thorn.json" : "vader.json");
    if (o.size() != (mouse ? 6 : 7) || o["v"].toInt(-1) != 1 ||
        o["kind"].toString() != (mouse ? "thorn" : "vader")) return;
    const auto stamp = o["stamp"].toInteger(-1);
    if (stamp <= 0 || stamp > nowMs || nowMs - stamp >= lifetime) return;
    const auto id = token(usb);
    if (id.isEmpty() || o["id"].toString() != id) return;
    const auto bus = o["bus"].toString();
    if (mouse) {
        const int percent = o["percent"].toInt(-1);
        if (bus != "2.4G" || percent < 0 || percent > 100) return;
        pad.remove("receiverOnly");
        pad.insert("battery",percent);
    } else {
        const int steps = o["steps"].toInt(-1), level = o["level"].toInt(-1);
        if ((bus != "USB" && bus != "2.4G") || (steps != 5 && steps != 10) ||
            level < 0 || level > steps) return;
        if (pad.value("receiverOnly").toBool() && bus != "2.4G") return;
        pad.remove("receiverOnly");
        pad.insert("level",level);
        pad.insert("steps",steps);
    }
    pad.insert("bus",bus);
    if (!expires || stamp + lifetime < expires) expires = stamp + lifetime;
}
