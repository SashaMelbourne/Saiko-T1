// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QCloseEvent>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QDir>
#include <stdio.h>
#include <QFrame>
#include <QBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QMessageBox>
#include <QPointer>
#include <QProgressBar>
#include <QPushButton>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTimer>
#include <QUuid>
#include <QWebEngineDownloadRequest>
#include <QWebEnginePage>
#include <QWebEngineProfile>
#include <cerrno>
#include <dirent.h>
#include <fcntl.h>
#include <linux/magic.h>
#include <memory>
#include <sys/stat.h>
#include <sys/vfs.h>
#include <unistd.h>

namespace FocusDownloadDetail {
inline bool acceptableName(const QString &name) {
    // No controls, bidi overrides, path components or desktop action files.
    static const QRegularExpression suspect(
        R"([\p{Cc}\p{Cf}\p{Zl}\p{Zp}/\\:*?"<>|]|[.](desktop|directory|lnk|url|webloc|service|socket|timer)$)",
        QRegularExpression::CaseInsensitiveOption);
    return !name.isEmpty() && name == name.trimmed() && !name.startsWith('.') && !name.endsWith('.') &&
           !name.startsWith('-') && !name.startsWith('~') && !name.contains(suspect) &&
           QFile::encodeName(name).size() <= 220;
}

inline QString suggestion(const QString &raw) {
    const auto name = raw.normalized(QString::NormalizationForm_C);
    return acceptableName(name) && !name.contains('%') && !name.contains('$')
               ? name
               : QStringLiteral("Загрузка.bin");
}

struct Descriptor {
    int fd = -1;
    explicit Descriptor(int value = -1) : fd(value) {}
    Descriptor(const Descriptor &) = delete;
    Descriptor &operator=(const Descriptor &) = delete;
    ~Descriptor() { reset(-1); }
    void reset(int value) {
        if (fd >= 0)
            ::close(fd);
        fd = value;
    }
    QByteArray path() const { return "/proc/self/fd/" + QByteArray::number(fd); }
};

inline bool openFolder(Descriptor &dir, const QString &path) {
    if (!path.startsWith('/') || path.contains(QChar::Null) || path != QDir::cleanPath(path))
        return false;
    constexpr int flags = O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC;
    dir.reset(::open("/", flags));
    for (const auto &part : path.split('/', Qt::SkipEmptyParts)) {
        if (part.startsWith('.') || dir.fd < 0)
            return false;
        dir.reset(::openat(dir.fd, QFile::encodeName(part).constData(), flags));
    }
    struct statfs fs{};
    struct stat st{};
    if (::fstatfs(dir.fd, &fs) || ::fstat(dir.fd, &st) || st.st_uid != ::getuid() || (st.st_mode & S_IWOTH))
        return false;
    switch (fs.f_type) {
    case EXT4_SUPER_MAGIC:
    case BTRFS_SUPER_MAGIC:
    case XFS_SUPER_MAGIC:
    case F2FS_SUPER_MAGIC:
    case TMPFS_MAGIC:
    case OVERLAYFS_SUPER_MAGIC:
    case BCACHEFS_SUPER_MAGIC:
    case 0x2fc12fc1: // ZFS
        return true;
    default:
        return false;
    }
}

inline bool sameObject(int a, int b) {
    struct stat first{}, second{};
    return !::fstat(a, &first) && !::fstat(b, &second) && first.st_dev == second.st_dev &&
           first.st_ino == second.st_ino;
}

#include "destination.h"

// Chromium only receives a private directory on the selected filesystem.
// No output file exists at the chosen name until a completed download is linked.
class Output {
    Descriptor parent, stage;
    QString folder;
    QByteArray temp, leaf;

  public:
    std::shared_ptr<Reservation> reservation;
    QString prepare(const QUrl &target, std::shared_ptr<Reservation> plan) {
        reservation = std::move(plan);
        if (!reservation)
            return "Проверьте папку назначения.";
        if (!target.isLocalFile() || !target.authority().isEmpty() || target.hasQuery() ||
            target.hasFragment())
            return "Выберите локальный файл.";
        const QString path = target.toLocalFile();
        const int boundary = path.lastIndexOf('/');
        folder = path.left(boundary);
        const auto name = path.mid(boundary + 1);
        if (boundary < 1 || !acceptableName(name))
            return "Выберите другое имя файла.";
        if (!openFolder(parent, folder))
            return "Выберите свою локальную папку без ссылок.";
        leaf = QFile::encodeName(name);
        struct stat st{};
        const auto validation = reservation->validate(parent.fd, leaf);
        if (!validation.isEmpty())
            return validation;
        const auto random = ".focus-" + QUuid::createUuid().toByteArray(QUuid::Id128);
        if (::mkdirat(parent.fd, random.constData(), 0700))
            return "Не удалось создать временную папку.";
        temp = random;
        stage.reset(::openat(parent.fd, temp.constData(), O_DIRECTORY | O_RDONLY | O_CLOEXEC | O_NOFOLLOW));
        if (::fstat(stage.fd, &st) || st.st_uid != ::getuid() || (st.st_mode & 0077) != 0) {
            stage.reset(-1);
            return "Временная папка недоступна.";
        }
        return {};
    }
    QString directory() const { return QString::fromLatin1(stage.path()); }
    QString name() const { return QFile::decodeName(leaf); }

    QString publish() const {
        Descriptor check;
        if (!openFolder(check, folder) || !sameObject(parent.fd, check.fd))
            return "Папка изменилась. Сохранение отменено.";
        Descriptor source(
            ::openat(stage.fd, leaf.constData(), O_RDONLY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK));
        struct stat info{};
        if (::fstat(source.fd, &info) || !S_ISREG(info.st_mode) || info.st_uid != ::getuid() ||
            info.st_nlink != 1 || ::fchmod(source.fd, 0600))
            return "Не удалось проверить скачанный файл.";
        if (::fsync(source.fd))
            return "Не удалось записать файл.";
        return reservation->publish(parent.fd, leaf, source.fd);
    }

    ~Output() {
        if (stage.fd < 0)
            return;
        // Only unlink entries in our pinned private directory, never recurse into paths.
        // A fresh file description has its own directory position, independent of Chromium.
        int duplicate = ::openat(stage.fd, ".", O_DIRECTORY | O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
        if (auto *dir = ::fdopendir(duplicate)) {
            while (const auto *entry = ::readdir(dir)) {
                if (qstrcmp(entry->d_name, ".") && qstrcmp(entry->d_name, ".."))
                    ::unlinkat(stage.fd, entry->d_name, 0);
            }
            ::closedir(dir);
        } else if (duplicate >= 0) {
            ::close(duplicate);
        }
        Descriptor check(
            ::openat(parent.fd, temp.constData(), O_DIRECTORY | O_RDONLY | O_CLOEXEC | O_NOFOLLOW));
        if (sameObject(check.fd, stage.fd))
            ::unlinkat(parent.fd, temp.constData(), AT_REMOVEDIR);
    }
};
} // namespace FocusDownloadDetail

#include "picker.h"

class FocusDownloads final : public QObject {
    using Request = QWebEngineDownloadRequest;
    using Output = FocusDownloadDetail::Output;
    Browser &window;
    QPointer<Request> current;
    QPointer<FocusPicker> picker;
    QPointer<QFrame> strip;
    QLabel *label;
    QProgressBar *bar;
    QPushButton *button;
    QTimer hide;
    std::unique_ptr<Output> output;
    bool confirming = false;

    void position() {
        if (!strip)
            return;
        strip->setFixedWidth(qMin(438, qMax(240, window.width() - 48)));
        strip->adjustSize();
        strip->move((window.width() - strip->width()) / 2, window.height() - strip->height() - 24);
    }

    void present(const QString &text, bool running = false) {
        hide.stop();
        bar->setVisible(running);
        button->setText(running ? "Отмена" : "Закрыть");
        label->setText(text);
        position();
        strip->show();
        strip->raise();
        if (!running)
            hide.start(5000);
    }

    void updateProgress() {
        if (!current)
            return;
        const auto total = current->totalBytes();
        const auto bytes = qMax<qint64>(current->receivedBytes(), 0);
        const auto name = label->fontMetrics().elidedText(output->name(), Qt::ElideMiddle, 186);
        QString amount = QLocale().formattedDataSize(bytes);
        if (total > 0) {
            const int percent = int(qBound(0., double(bytes) * 100. / double(total), 100.));
            bar->setVisible(true);
            bar->setRange(0, 100);
            bar->setValue(percent);
            amount = QString::number(percent) + '%';
        } else {
            bar->hide();
        }
        label->setText(name + "   " + amount);
    }

    void finish(Request::DownloadState state, bool notify = true) {
        if (!current)
            return;
        auto *d = current.data();
        current.clear();
        disconnect(d, nullptr, this, nullptr);
        QString text;
        if (state == Request::DownloadCompleted) {
            text = output->publish();
            if (text.isEmpty())
                text = "Сохранено   " + label->fontMetrics().elidedText(output->name(), Qt::ElideMiddle, 178);
        } else {
            text = state == Request::DownloadCancelled ? "Скачивание отменено." : "Не удалось скачать файл.";
            d->cancel();
        }
        d->deleteLater();
        output.reset();
        if (notify && strip)
            present(text);
    }

    void request(Request *d) {
        const auto source = d->url();
        if (QApplication::activeModalWidget() || current || picker || confirming || !d->page() ||
            !d->page()->isVisible() || !window.isVisible() || d->isSavePageDownload() ||
            d->state() != Request::DownloadRequested || !source.isValid() || source.host().isEmpty() ||
            source.authority().contains('@') || (source.scheme() != "https" && source.scheme() != "http")) {
            d->cancel();
            return;
        }
        hide.stop();
        strip->hide();
        QPointer<Request> guard(d);
        const auto origin =
            source.toString(QUrl::RemovePath | QUrl::RemoveQuery | QUrl::RemoveFragment | QUrl::FullyEncoded);
        QPointer<QWebEnginePage> document = d->page();
        const auto pageUrl = document->url();
        FocusPicker dialog(&window, origin, FocusDownloadDetail::suggestion(d->suggestedFileName()));
        picker = &dialog;
        dialog.setObjectName("focusSave");
        dialog.setWindowModality(Qt::WindowModal);
        const auto cancel = [&dialog] { dialog.withdrawSave(); };
        connect(d, &QObject::destroyed, &dialog, cancel);
        connect(document, &QObject::destroyed, &dialog, cancel);
        connect(document, &QWebEnginePage::loadStarted, &dialog, cancel);
        connect(document, &QWebEnginePage::urlChanged, &dialog, cancel);
        connect(document, &QWebEnginePage::visibleChanged, &dialog, cancel);
        connect(document, &QWebEnginePage::renderProcessTerminated, &dialog, cancel);
        connect(document, &QWebEnginePage::windowCloseRequested, &dialog, cancel);
        connect(qApp, &QCoreApplication::aboutToQuit, &dialog, cancel);
        if (!dialog.ready()) {
            picker.clear();
            d->cancel();
            present("Нет доступной папки для сохранения.");
            return;
        }
        const int choice = dialog.exec();
        picker.clear();
        if (!guard)
            return;
        const auto urls = dialog.selectedUrls();
        if (choice != QDialog::Accepted || urls.size() != 1 || !dialog.approval() || !window.isVisible() ||
            !document || document != d->page() || !document->isVisible() || document->url() != pageUrl ||
            d->state() != Request::DownloadRequested || d->url() != source) {
            d->cancel();
            return;
        }
        output = std::make_unique<Output>();
        const auto problem = output->prepare(urls.first(), dialog.approval());
        if (!problem.isEmpty()) {
            output.reset();
            d->cancel();
            present(problem);
            return;
        }
        d->setDownloadDirectory(output->directory());
        d->setDownloadFileName(output->name());
        if (d->downloadDirectory() != output->directory() || d->downloadFileName() != output->name()) {
            output.reset();
            d->cancel();
            present("Не удалось выбрать место для файла.");
            return;
        }
        current = d;
        connect(d, &Request::receivedBytesChanged, this, &FocusDownloads::updateProgress);
        connect(d, &Request::totalBytesChanged, this, &FocusDownloads::updateProgress);
        connect(d, &Request::stateChanged, this, [this](Request::DownloadState state) {
            if (state == Request::DownloadCompleted || state == Request::DownloadInterrupted ||
                state == Request::DownloadCancelled)
                finish(state);
        });
        connect(d, &QObject::destroyed, this, [this] {
            current.clear();
            output.reset();
            if (strip)
                present("Скачивание прервано.");
        });
        present("Скачивание…", true);
        updateProgress();
        d->accept();
    }

    bool eventFilter(QObject *watched, QEvent *event) override {
        if (watched != &window)
            return false;
        if (event->type() == QEvent::Resize && strip && strip->isVisible())
            position();
        if (event->type() != QEvent::Close)
            return false;
        if (picker || confirming) {
            if (picker)
                picker->withdrawSave();
            event->ignore();
            return true;
        }
        if (!current)
            return false;
        confirming = true;
        QMessageBox confirm(QMessageBox::Question, "Скачивание", "Отменить скачивание и закрыть окно?",
                            QMessageBox::NoButton, &window);
        auto *stay = confirm.addButton("Продолжить", QMessageBox::RejectRole);
        auto *stop = confirm.addButton("Отменить и выйти", QMessageBox::DestructiveRole);
        confirm.setDefaultButton(stay);
        confirm.setEscapeButton(stay);
        confirm.exec();
        confirming = false;
        if (confirm.clickedButton() != stop) {
            event->ignore();
            return true;
        }
        finish(Request::DownloadCancelled, false);
        return false;
    }

  public:
    void setColors(const QColor &surface, const QColor &ink, const QColor &accent) {
        const auto shade = [&](int opacity) {
            return QString("rgba(%1,%2,%3,%4)").arg(ink.red()).arg(ink.green()).arg(ink.blue()).arg(opacity);
        };
        strip->setStyleSheet(
            QString("QFrame#focusTransfer {background:%1; border: 1px solid %4; border-radius:12px;}"
                    "QLabel {color:%2; background:transparent;}"
                    "QPushButton {color:%2; background:transparent; border:1px solid transparent;"
                    " border-radius:7px; padding:5px 9px; font-weight:500;}"
                    "QPushButton:hover {background:%4;} QPushButton:pressed {background:%5;}"
                    "QPushButton:focus {border:1px solid %3;}"
                    "QProgressBar {background:%4; border:none; border-radius:2px;}"
                    "QProgressBar::chunk {background:%3; border-radius:2px;}")
                .arg(surface.name(), ink.name(), accent.name(), shade(28), shade(48)));
    }

    FocusDownloads(QWebEngineProfile &profile, Browser &owner)
        : QObject(&owner), window(owner), strip(new QFrame(&owner)), label(new QLabel(strip)),
          bar(new QProgressBar(strip)), button(new QPushButton(strip)) {
        strip->setObjectName("focusTransfer");
        strip->hide();
        const auto palette = owner.palette();
        setColors(palette.base().color(), palette.text().color(), palette.highlight().color());
        label->setObjectName("focusDownloadText");
        label->setTextFormat(Qt::PlainText);
        label->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        bar->setFixedHeight(5);
        bar->setTextVisible(false);
        bar->setAccessibleName("Ход скачивания");
        button->setObjectName("focusDownloadAction");
        auto layout = new QHBoxLayout(strip);
        layout->setContentsMargins(16, 11, 12, 11);
        layout->setSpacing(6);
        auto info = new QVBoxLayout;
        info->setSpacing(6);
        info->addWidget(label);
        info->addWidget(bar);
        layout->addLayout(info, 1);
        layout->addWidget(button);
        hide.setSingleShot(true);
        connect(button, &QPushButton::clicked, this, [this] {
            if (current)
                finish(Request::DownloadCancelled);
            else
                strip->hide();
        });
        connect(&hide, &QTimer::timeout, strip, &QWidget::hide);
        window.installEventFilter(this);
        connect(&profile, &QWebEngineProfile::downloadRequested, this, &FocusDownloads::request);
    }
    ~FocusDownloads() override {
        finish(Request::DownloadCancelled, false);
        delete strip.data();
    }
    bool isActive() const { return current || picker; }
};
