#pragma once
#include <QString>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace SearchMaterialPreference {
// Shared, explicit RC preference. No write path.
// Reject symlinks, broadly readable files, malformed/oversize JSON or values.
inline QString read(const QString &path) {
    const auto encoded=QFile::encodeName(path);
    const int fd=::open(encoded.constData(),O_RDONLY|O_NOFOLLOW|O_CLOEXEC|O_NONBLOCK);
    if (fd<0) return QStringLiteral("clear");
    struct stat s{};
    if (::fstat(fd,&s)!=0 || !S_ISREG(s.st_mode) || s.st_uid!=::getuid()
        || (s.st_mode&0077) || s.st_size<2 || s.st_size>4096) {
        ::close(fd); return QStringLiteral("clear");
    }
    QFile file;
    if (!file.open(fd,QIODevice::ReadOnly,QFileDevice::AutoCloseHandle)) {
        ::close(fd); return QStringLiteral("clear");
    }
    const auto bytes=file.read(4097);
    if (bytes.size()>4096 || file.error()!=QFile::NoError) return QStringLiteral("clear");
    QJsonParseError error{};
    const auto doc=QJsonDocument::fromJson(bytes,&error);
    const auto obj=doc.object();
    const auto value=obj.value("rcRegular");
    return error.error==QJsonParseError::NoError && value.isBool() && value.toBool()
        ? QStringLiteral("regular") : QStringLiteral("clear");
}
inline QString path() {
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
        +QStringLiteral("/saiko-t1/rc1-preferences.json");
}
inline QString resolve(bool cliSet,const QString &cli,const QString &filePath) {
    return cliSet ? (cli=="regular"?QStringLiteral("regular"):QStringLiteral("clear")) : read(filePath);
}
}
