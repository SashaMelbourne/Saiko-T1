// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QAbstractListModel>
#include <QDBusConnection>
#include <QDesktopServices>
#include <QDragEnterEvent>
#include <QFileSystemWatcher>
#include <QFutureWatcher>
#include <QImageReader>
#include <QMimeData>
#include <QMimeDatabase>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QCoreApplication>
#include <QQuickImageProvider>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QTemporaryDir>
#include <QTemporaryFile>
#include <QTimer>
#include <QtConcurrentRun>

// Decode at thumbnail size on the engine's image thread. Do the small
// corner crop once, so delegates need no texture layers during a drag.
class ShelfThumbnails final : public QQuickImageProvider {
public:
    ShelfThumbnails() : QQuickImageProvider(QQuickImageProvider::Image,ForceAsynchronousImageLoading) {}
    QImage requestImage(const QString &id,QSize *size,const QSize &) override {
        const QUrl url(id.startsWith("file:") ? id : QUrl::fromPercentEncoding(id.toUtf8()));
        if (!url.isLocalFile() || !url.host().isEmpty()) return {};
        QImageReader reader(url.toLocalFile());
        reader.setAutoTransform(true);
        const QSize original=reader.size();
        if (!original.isValid() || original.isEmpty()) return {};
        const QSize target=original.scaled(112,112,Qt::KeepAspectRatio).expandedTo({1,1});
        reader.setScaledSize(target);
        auto source=reader.read();
        if (source.isNull()) return {};
        if (size) *size=source.size();
        QImage result(source.size(),QImage::Format_ARGB32_Premultiplied);
        result.fill(Qt::transparent);
        QPainter paint(&result);
        paint.setRenderHint(QPainter::Antialiasing);
        QPainterPath clip;
        const int radius=qMin(17,qMin(source.width(),source.height())/4);
        clip.addRoundedRect(QRectF(result.rect()),radius,radius);
        paint.setClipPath(clip);
        paint.drawImage(0,0,source);
        return result;
    }
};

// One transient model shared by all virtual desktops on this output.
// Caller-owned paths are references only. The only owned files are in a
// private, randomly named runtime directory created for image-only drops.
class ShelfStore : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    Q_PROPERTY(bool incoming READ incoming NOTIFY incomingChanged)
    Q_PROPERTY(bool outgoing MEMBER outgoing NOTIFY outgoingChanged)
    Q_PROPERTY(QPointF landing MEMBER landing NOTIFY landingChanged)
    Q_PROPERTY(QVariantMap recent READ recent NOTIFY recentChanged)
    Q_PROPERTY(int occupied MEMBER occupied NOTIFY occupiedChanged)
public:
    // A layout switch destroys the view and its PanelController. Retain the
    // references (and owned image directory) only in this plasmashell process.
    static ShelfStore *attach(int output, QObject *panel) {
        static QHash<int,QPointer<ShelfStore>> stores;
        auto &store=stores[output];
        if (!store) store=new ShelfStore(QCoreApplication::instance());
        store->owner=panel;
        return store;
    }
    void detach(QObject *panel) {
        if (owner!=panel) return;
        owner=nullptr;
        leave.stop();
        setIncoming(false);
        outgoing=false;
        landing={};
        occupied=0;
        dismiss();
    }

    explicit ShelfStore(QObject *parent):QAbstractListModel(parent) {
        leave.setSingleShot(true);
        connect(&leave,&QTimer::timeout,this,[this]{ setIncoming(false); });
        connect(&watch,&QFileSystemWatcher::fileChanged,this,[this](const QString &path){
            const auto url=QUrl::fromLocalFile(path);
            if (!QFileInfo(path).isFile()) {
                removeFile(url);
                if (url==current.value("fileUrl").toUrl()) dismiss();
            } else if (!watch.files().contains(path)) watch.addPath(path);
        });
        QDBusConnection::sessionBus().connect("org.kde.Spectacle",QString(),
            "org.kde.Spectacle","ScreenshotTaken",this,SLOT(screenshot(QString)));
    }
    int rowCount(const QModelIndex &parent={}) const override { return parent.isValid()?0:files.size(); }
    enum Role { FileUrl=Qt::UserRole+1, Label, Icon, Preview };
    QHash<int,QByteArray> roleNames() const override {
        return {{FileUrl,"fileUrl"},{Label,"fileLabel"},{Icon,"fileIcon"},{Preview,"imageFile"}};
    }
    QVariant data(const QModelIndex &idx,int role) const override {
        if (!idx.isValid() || idx.row()<0 || idx.row()>=files.size()) return {};
        return files.at(idx.row()).value(roleNames().value(role));
    }
    bool incoming() const { return hovering; }
    QVariantMap recent() const { return current; }
    Q_SIGNAL void incomingChanged();
    Q_SIGNAL void outgoingChanged();
    Q_SIGNAL void landingChanged();
    Q_SIGNAL void occupiedChanged();
    Q_SIGNAL void countChanged();
    Q_SIGNAL void recentChanged();
    Q_SIGNAL void arrived();
    Q_SIGNAL void timerRequested(int seconds);
    bool outgoing=false;
    int occupied=0;
    QPointF landing;

    void leaveLater() { if (hovering) leave.start(185); }
    bool drag(QDropEvent *event,const QPointF &pos) {
        const auto *mime=event->mimeData();
        if (files.size()+pending>=limit) {
            setIncoming(false);
            return false;
        }
        if (outgoing || !mime || !event->possibleActions().testFlag(Qt::CopyAction)
            || !(mime->hasUrls() || mime->hasImage() || mime->hasFormat("image/png")
                 || mime->hasFormat("image/jpeg") || mime->hasFormat("image/webp"))) return false;
        leave.stop();
        if (event->type()==QEvent::Drop) {
            landing=pos;
            Q_EMIT landingChanged();
            bool accepted=false;
            for (const auto &url : mime->urls()) {
                if (files.size()+pending>=limit) break;
                accepted=add(url) || accepted;
            }
            if (!accepted && files.size()+pending<limit) accepted=saveImage(mime);
            setIncoming(false);
            if (!accepted) return false;
        } else setIncoming(true);
        event->setDropAction(Qt::CopyAction);
        event->accept();
        return true;
    }

    Q_INVOKABLE void removeFile(const QUrl &url) {
        const int row=find(url);
        if (row<0) return;
        beginRemoveRows({},row,row);
        files.removeAt(row);
        endRemoveRows();
        Q_EMIT countChanged();
        forget(url);
    }
    Q_INVOKABLE void clear() {
        ++generation;
        if (files.isEmpty()) return;
        const auto previous=files;
        beginRemoveRows({},0,files.size()-1);
        files.clear();
        endRemoveRows();
        Q_EMIT countChanged();
        for (const auto &entry:previous) forget(entry.value("fileUrl").toUrl());
    }
    Q_INVOKABLE void dismiss() {
        if (current.isEmpty()) return;
        const auto url=current.value("fileUrl").toUrl();
        current.clear();
        Q_EMIT recentChanged();
        forget(url);
    }
    Q_INVOKABLE void pinRecent() {
        const auto url=current.value("fileUrl").toUrl();
        if (url.isEmpty()) return;
        landing=QPointF(0,0);
        Q_EMIT landingChanged();
        if (add(url)) dismiss();
    }
    Q_INVOKABLE void completed(const QString &path) {
        if (QDir::isAbsolutePath(path)) show(QUrl::fromLocalFile(path),"complete");
    }
    Q_INVOKABLE void download(const QString &name) {
        if (name.isEmpty() || name.contains('/') || name==".." || name==".") return;
        const auto path=QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
        if (!path.isEmpty()) show(QUrl::fromLocalFile(QDir(path).filePath(name)),"download");
    }
    Q_INVOKABLE void openFolder(const QUrl &url) {
        if (!local(url)) return;
        const QFileInfo target(url.toLocalFile());
        if (target.isDir()) QDesktopServices::openUrl(url);
        else if (target.absoluteDir().exists()) QDesktopServices::openUrl(QUrl::fromLocalFile(target.absolutePath()));
    }
    // Klipper already owns a local image for a new bitmap. Never enumerate
    // history, read text entries, or depend on focus for clipboard access.
    Q_INVOKABLE void copiedImage(QAbstractItemModel *model) {
        if (!model || !model->rowCount()) return;
        const auto idx=model->index(0,0);
        const auto roles=model->roleNames();
        const int type=roles.key("type",-1), icon=roles.key("decoration",-1);
        // Same role as Plasma's ImageItemDelegate. imageSize becomes
        // available only after requesting the decoration.
        if (type<0 || icon<0 || model->data(idx,type).toInt()!=4) return;
        const auto url=model->data(idx,icon).toUrl();
        if (local(url)) show(url,"clipboard");
    }
private Q_SLOTS:
    void screenshot(const QString &name) {
        if (!owner || name.isEmpty()) return;
        show(name.startsWith('/') ? QUrl::fromLocalFile(name) : QUrl(name),"screenshot");
    }
private:
    QPointer<QObject> owner;
    static constexpr int limit=32;
    QVector<QVariantMap> files;
    QVariantMap current;
    QFileSystemWatcher watch;
    QTimer leave;
    bool hovering=false;
    int generation=0, pending=0;
    // Exported URLs can outlive a chip, its drag and even the left layout.
    // Keep published PNGs under the private login-session runtime directory.
    std::shared_ptr<QTemporaryDir> temporary;
    static bool local(const QUrl &url) {
        return url.isLocalFile() && url.host().isEmpty() && QDir::isAbsolutePath(url.toLocalFile());
    }
    void setIncoming(bool value) {
        if (value==hovering) return;
        hovering=value;
        Q_EMIT incomingChanged();
    }
    int find(const QUrl &url) const {
        for (int i=0;i<files.size();++i)
            if (files.at(i).value("fileUrl").toUrl()==url) return i;
        return -1;
    }
    QVariantMap describe(const QUrl &url) const {
        if (!local(url)) return {};
        const QFileInfo info(url.toLocalFile());
        if (!info.isFile() || !info.isReadable()) return {};
        const auto mime=QMimeDatabase().mimeTypeForFile(info,QMimeDatabase::MatchExtension);
        const bool image=QStringList{"png","jpg","jpeg","webp","avif","bmp","gif","heic"}
            .contains(info.suffix().toLower());
        return {{"fileUrl",url},{"fileLabel",info.fileName()},{"fileIcon",mime.iconName()},
                {"imageFile",image},{"fallback",mime.genericIconName()}};
    }
    void show(const QUrl &url,const QString &kind) {
        if (find(url)>=0 || url==current.value("fileUrl").toUrl()) return;
        auto info=describe(url);
        if (info.isEmpty()) return;
        if (kind!="download" && kind!="complete" && !info.value("imageFile").toBool()) {
            if (kind!="clipboard" || !QImageReader(url.toLocalFile()).canRead()) return;
            info["imageFile"]=true;
        }
        info["kind"]=kind;
        dismiss();
        current=info;
        watch.addPath(url.toLocalFile());
        Q_EMIT recentChanged();
    }
    bool add(const QUrl &input) {
        if (!local(input)) return false;
        const auto url=QUrl::fromLocalFile(QDir::cleanPath(input.toLocalFile()));
        if (find(url)>=0) return true;
        if (files.size()+pending>=limit) return false;
        auto info=describe(url);
        if (info.isEmpty()) return false;
        if (current.value("fileUrl").toUrl()==url && current.value("kind")=="clipboard") {
            info["imageFile"]=true;
            info["fileLabel"]="PNG";
        }
        if (!watch.files().contains(url.toLocalFile())) watch.addPath(url.toLocalFile());
        beginInsertRows({},0,0);
        files.prepend(info);
        endInsertRows();
        Q_EMIT countChanged();
        Q_EMIT arrived();
        if (current.value("fileUrl").toUrl()==url) dismiss();
        return true;
    }
    void forget(const QUrl &url) {
        if (find(url)>=0 || url==current.value("fileUrl").toUrl()) return;
        if (watch.files().contains(url.toLocalFile())) watch.removePath(url.toLocalFile());
    }
    bool saveImage(const QMimeData *mime) {
        if (pending>=3) return false;
        QByteArray encoded;
        QImage bitmap;
        for (const char *name:{"image/png","image/jpeg","image/webp"}) {
            if (mime->hasFormat(name)) encoded=mime->data(name);
            if (!encoded.isEmpty()) break;
        }
        if (encoded.isEmpty() && mime->hasImage()) bitmap=qvariant_cast<QImage>(mime->imageData());
        if ((encoded.isEmpty() && bitmap.isNull()) || encoded.size()>32*1024*1024
            || bitmap.sizeInBytes()>128*1024*1024) return false;
        if (!temporary) {
            const auto runtime=QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
            // Avoid leaving a permanent copy in Qt's /tmp fallback.
            const auto session=qEnvironmentVariable("XDG_RUNTIME_DIR");
            if (!QDir::isAbsolutePath(session) ||
                QDir::cleanPath(session)!=QDir::cleanPath(runtime)) return false;
            temporary=std::make_shared<QTemporaryDir>(runtime+"/saiko-shelf-XXXXXX");
            // Recipients may put files alongside the exported PNG. Never
            // recursively delete that directory when plasmashell restarts.
            temporary->setAutoRemove(false);
        }
        if (!temporary->isValid()) return false;
        ++pending;
        const int request=generation;
        auto *result=new QFutureWatcher<QString>(this);
        connect(result,&QFutureWatcher<QString>::finished,this,[this,result,request]{
            --pending;
            const auto path=result->result();
            result->deleteLater();
            if (path.isEmpty()) return;
            // Only a cancelled or rejected, never published drop can be discarded.
            if (request!=generation || !add(QUrl::fromLocalFile(path))) QFile::remove(path);
        });
        result->setFuture(QtConcurrent::run([dir=temporary,encoded,bitmap]() mutable -> QString {
            if (bitmap.isNull()) bitmap=QImage::fromData(encoded);
            if (bitmap.isNull() || bitmap.sizeInBytes()>128*1024*1024) return {};
            // Keep space for the desktop's other runtime files even when
            // several large images arrive together. Do this off the UI thread.
            const QStorageInfo storage(dir->path());
            if (storage.isValid() && storage.bytesAvailable() >= 0 &&
                storage.bytesAvailable() < 3*bitmap.sizeInBytes()+64*1024*1024) return {};
            QTemporaryFile png(dir->filePath("Image-XXXXXX.png"));
            if (!png.open() || !bitmap.save(&png,"PNG") || !png.flush()) return {};
            png.setAutoRemove(false);
            return png.fileName();
        }));
        return true;
    }
};
