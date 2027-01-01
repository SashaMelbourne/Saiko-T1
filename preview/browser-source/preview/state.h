// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "policy.h"
#include <QtCore/QByteArray>
#include <QtCore/QCryptographicHash>
#include <QtCore/QDir>
#include <QtCore/QFileInfo>
#include <QtCore/QFile>
#include <QtCore/QRandomGenerator>
#include <QtCore/QUrl>
#include <QtCore/QList>
#include <optional>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <cerrno>

namespace Resume {
constexpr int limit = 32;
constexpr int byteLimit = 65536;
struct Snapshot {
    QList<QUrl> urls;
    int selected = 0;
    bool restoring = false;
    bool operator==(const Snapshot &) const = default;
};
inline QByteArray encode(const Snapshot &s) {
    if (s.urls.size() > limit || s.selected < 0 || s.selected >= qMax(1,int(s.urls.size())) ||
        (s.restoring && s.urls.isEmpty())) return {};
    QByteArray body = "focus-tabs-v1\n" + QByteArray::number(s.selected) + "\n" +
                      (s.restoring ? "attempt\n" : "ready\n");
    for (const auto &url : s.urls) {
        if (!url.isEmpty() && !eligible(url)) return {};
        body += (url.isEmpty() ? QByteArray("-") : url.toEncoded(QUrl::FullyEncoded)) + '\n';
    }
    const auto hash = QCryptographicHash::hash(body, QCryptographicHash::Sha256).toHex();
    if (body.size() + hash.size() + 1 > byteLimit) return {};
    return body + hash + '\n';
}
inline std::optional<Snapshot> decode(const QByteArray &raw) {
    if (raw.size() > byteLimit || !raw.startsWith("focus-tabs-v1\n") || !raw.endsWith('\n') ||
        raw.count('\n') < 4 || raw.count('\n') > limit + 4) return std::nullopt;
    const auto parts = raw.split('\n');
    Snapshot s;
    s.selected = parts.at(1).toInt();
    s.restoring = parts.at(2) == "attempt";
    for (int i = 3; i < parts.size() - 2; ++i) {
        const auto &v = parts.at(i);
        const auto u = v == "-" ? QUrl() : QUrl::fromEncoded(v, QUrl::StrictMode);
        if (v != "-" && (!eligible(u) || u.toEncoded(QUrl::FullyEncoded) != v)) return std::nullopt;
        s.urls.push_back(u);
    }
    // Reject noncanonical records, duplicate fields and torn writes. This is
    // an error detector. Authorization comes from the fixed replay policy.
    if (encode(s) != raw) return std::nullopt;
    return s;
}
struct SessionCodec {
    using Data=Snapshot;
    static constexpr char name[]="tabs-v1";
    static auto encode(const Snapshot &s) { return Resume::encode(s); }
    static auto decode(const QByteArray &b) { return Resume::decode(b); }
};
template<class Codec> struct PrivateStore {
    using Snapshot=typename Codec::Data;
    static constexpr const char *name=Codec::name;
    struct File {
        const int fd;
        explicit File(int v) : fd(v) {}
        File(const File &) = delete;
        ~File() { if (fd >= 0) ::close(fd); }
    };
    File root;
    explicit PrivateStore(const QString &dir) : root(openRoot(dir)) {}
    static int openRoot(const QString &path) {
        if (!QDir::isAbsolutePath(path) || QFileInfo(path).canonicalFilePath() != path) return -1;
        const int fd = ::open(QFile::encodeName(path).constData(), O_DIRECTORY|O_RDONLY|O_CLOEXEC|O_NOFOLLOW);
        if (fd < 0) return -1;
        struct stat st{};
        if (!::fstat(fd, &st) && S_ISDIR(st.st_mode) && st.st_uid == getuid() &&
            (st.st_mode & 0777) == 0700) return fd;
        ::close(fd);
        return -1;
    }
    static bool valid(const struct stat &s) {
        return S_ISREG(s.st_mode) && s.st_uid == getuid() && s.st_nlink == 1 &&
               (s.st_mode & 07777) == 0600 && s.st_size > 0 && s.st_size <= byteLimit;
    }
    std::optional<Snapshot> read() const {
        if (root.fd < 0) return std::nullopt;
        struct stat before{};
        if (::fstatat(root.fd,name,&before,AT_SYMLINK_NOFOLLOW) != 0) {
            if (errno == ENOENT) return Snapshot{};
            return std::nullopt;
        }
        if (!valid(before)) return std::nullopt;
        File in(::openat(root.fd, name, O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK));
        struct stat st{};
        if (in.fd < 0 || ::fstat(in.fd, &st) != 0 || !valid(st) ||
            before.st_dev != st.st_dev || before.st_ino != st.st_ino) return std::nullopt;
        QByteArray data(st.st_size + 1, Qt::Uninitialized);
        qsizetype pos = 0;
        while (pos < data.size()) {
            const ssize_t n = ::read(in.fd, data.data()+pos, data.size()-pos);
            if (n < 0 && errno == EINTR) continue;
            if (n < 0) return std::nullopt;
            if (n == 0) break;
            pos += n;
        }
        if (pos != st.st_size) return std::nullopt;
        data.truncate(pos);
        return Codec::decode(data);
    }
    // The existing application lock serializes writers. Never follow a
    // target link or use direct writes. Pin the private directory through fsync.
    bool write(const Snapshot &next, const Snapshot &expected) const {
        const auto bytes = Codec::encode(next);
        if (bytes.isEmpty() || read() != expected) return false;
        const auto stage = ".tabs-write-" + QByteArray::number(QRandomGenerator::system()->generate64(),16);
        File tmp(::openat(root.fd,stage.constData(),O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600));
        if (tmp.fd < 0) return false;
        const auto discard = [&]() { ::unlinkat(root.fd,stage.constData(),0); return false; };
        qsizetype pos = 0;
        while (pos < bytes.size()) {
            const ssize_t n = ::write(tmp.fd, bytes.constData()+pos, bytes.size()-pos);
            if (n < 0 && errno == EINTR) continue;
            if (n <= 0) return discard();
            pos += n;
        }
        if (::fsync(tmp.fd) != 0 || read() != expected) return discard();
        if (::renameat(root.fd, stage.constData(), root.fd, name) != 0) return discard();
        return ::fsync(root.fd) == 0;
    }
};
using Store=PrivateStore<SessionCodec>;
} // namespace Resume
