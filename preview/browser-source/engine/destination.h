// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
// Included inside FocusDownloadDetail after Descriptor, openFolder and sameObject.
// Linux renameat2 declarations must be included outside the namespace (<stdio.h>).

class Reservation final {
    enum State { Fresh, Invalid, Vacant, Pending, Approved };
    State state = Fresh;
    Descriptor parent, original;
    QString folder;
    QByteArray name, backup;
    struct stat expected{};

    static bool absent(int dir, const QByteArray &child) {
        struct stat st{};
        return ::fstatat(dir, child.constData(), &st, AT_SYMLINK_NOFOLLOW) == -1 && errno == ENOENT;
    }

    static bool sameTime(const timespec &a, const timespec &b) {
        return a.tv_sec == b.tv_sec && a.tv_nsec == b.tv_nsec;
    }

    bool sameFolder(int fd) const {
        Descriptor now;
        struct stat dir{};
        return sameObject(parent.fd, fd) && openFolder(now, folder) && sameObject(now.fd, fd) &&
               !::fstat(fd, &dir) && (original.fd < 0 || !(dir.st_mode & S_IWGRP));
    }

    bool matches(const QByteArray &child, bool moved) const {
        struct stat st{}, held{};
        if (::fstatat(parent.fd, child.constData(), &st, AT_SYMLINK_NOFOLLOW) ||
            ::fstat(original.fd, &held))
            return false;
        // rename updates ctime. After the move compare it with the pinned file
        // instead of the pre-rename timestamp, retaining the original mtime.
        return st.st_ino == expected.st_ino && st.st_dev == expected.st_dev &&
               st.st_mode == expected.st_mode && st.st_uid == expected.st_uid &&
               st.st_gid == expected.st_gid && st.st_nlink == 1 && st.st_size == expected.st_size &&
               sameTime(st.st_mtim, expected.st_mtim) && sameTime(st.st_ctim, held.st_ctim) &&
               (moved || sameTime(st.st_ctim, expected.st_ctim));
    }

    bool unchanged(int fd) const {
        if (!sameFolder(fd))
            return false;
        return state == Vacant ? absent(fd, name) : absent(fd, backup) && matches(name, false);
    }

    QString recover() const {
        // Never move an unknown backup or overwrite a new occupant of the chosen name.
        struct stat st{};
        if (!::fstatat(parent.fd, backup.constData(), &st, AT_SYMLINK_NOFOLLOW) &&
            st.st_dev == expected.st_dev && st.st_ino == expected.st_ino &&
            !::renameat2(parent.fd, backup.constData(), parent.fd, name.constData(), RENAME_NOREPLACE))
            return QStringLiteral("Не удалось сохранить файл. Прежнее имя восстановлено.");
        return QStringLiteral("Сохранение прервано. Проверьте папку и файл «%1».").arg(backupName());
    }

public:
    QString inspect(const QUrl &target) {
        if (state != Fresh) {
            state = Invalid;
            return QStringLiteral("Выберите файл заново.");
        }
        state = Invalid;
        if (!target.isValid() || target.scheme() != QLatin1String("file") || !target.authority().isEmpty() ||
            target.hasQuery() || target.hasFragment())
            return QStringLiteral("Выберите локальный файл.");
        const QString path = target.toLocalFile();
        const auto slash = path.lastIndexOf(u'/');
        const auto leaf = path.mid(slash + 1);
        if (slash < 1 || QUrl::fromLocalFile(path) != target || !acceptableName(leaf) ||
            QFile::decodeName(QFile::encodeName(path)) != path)
            return QStringLiteral("Выберите другое имя файла.");
        folder = path.left(slash);
        if (!openFolder(parent, folder))
            return QStringLiteral("Проверьте папку");
        name = QFile::encodeName(leaf);
        original.reset(::openat(parent.fd, name.constData(), O_PATH | O_NOFOLLOW | O_CLOEXEC));
        if (original.fd < 0) {
            if (errno != ENOENT)
                return QStringLiteral("Не удалось проверить имя файла.");
            state = Vacant;
            return {};
        }
        constexpr auto forbidden = S_ISUID | S_ISGID | S_ISVTX | S_IXUSR | S_IXGRP | S_IXOTH | S_IWGRP | S_IWOTH;
        if (::fstat(original.fd, &expected) || !S_ISREG(expected.st_mode) || expected.st_uid != ::getuid() ||
            expected.st_nlink != 1 || (expected.st_mode & forbidden) || !(expected.st_mode & S_IWUSR) ||
            !(expected.st_mode & S_IRUSR) || !sameFolder(parent.fd))
            return QStringLiteral("Замена недоступна");
        const auto dot = leaf.lastIndexOf(u'.');
        QString previous = leaf;
        previous.insert(dot > 0 ? dot : leaf.size(), QStringLiteral(" (предыдущий)"));
        backup = QFile::encodeName(previous);
        if (!acceptableName(previous) || !absent(parent.fd, backup))
            return QStringLiteral("Имя копии недоступно");
        if (!matches(name, false))
            return QStringLiteral("Файл изменился");
        state = Pending;
        return {};
    }

    bool existing() const { return state == Pending || state == Approved; }
    QString backupName() const { return QFile::decodeName(backup); }

    bool approve() {
        if ((state == Pending || state == Vacant) && unchanged(parent.fd)) {
            if (state == Pending)
                state = Approved;
            return true;
        }
        state = Invalid;
        return false;
    }

    QString validate(int parentFd, const QByteArray &leaf) const {
        if ((state != Approved && state != Vacant) || leaf != name || !unchanged(parentFd))
            return QStringLiteral("Файл или папка изменились. Сохранение отменено.");
        return {};
    }

    QString publish(int parentFd, const QByteArray &leaf, int sourceFd) const {
        struct stat src{}, dir{};
        if (::fstat(sourceFd, &src) || ::fstat(parentFd, &dir) || src.st_dev != dir.st_dev ||
            !S_ISREG(src.st_mode) || src.st_uid != ::getuid() || src.st_nlink != 1 ||
            (src.st_mode & 07777) != 0600 || sameObject(sourceFd, original.fd))
            return QStringLiteral("Не удалось проверить скачанный файл.");
        const auto source = QByteArray("/proc/self/fd/") + QByteArray::number(sourceFd);
        const auto problem = validate(parentFd, leaf);
        if (!problem.isEmpty())
            return problem;
        // Each operation refuses replacement, but the pair is NOT atomic. A concurrent
        // writer can change the name before rename or fill the gap before linkat.
        // Keep the previous file beside the target, never in the auto-cleaned stage.
        if (state == Approved) {
            if (::renameat2(parent.fd, name.constData(), parent.fd, backup.constData(), RENAME_NOREPLACE))
                return QStringLiteral("Не удалось сохранить резервную копию. Выберите другое имя.");
            if (!sameFolder(parentFd) || !matches(backup, true))
                return recover();
        }
        if (::linkat(AT_FDCWD, source.constData(), parent.fd, name.constData(), AT_SYMLINK_FOLLOW))
            return state == Approved ? recover() : QStringLiteral("Не удалось сохранить файл. Проверьте имя.");
        return {};
    }
};
